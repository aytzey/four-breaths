#include "Story.h"
#include "Yards.h"
#include "Goods.h"
#include "Elements.h"
#include "Calling.h"
#include <algorithm>
#include <cmath>

/** The words are in data/story.json (steps, chapters, elders), wishes.json, letters.json, visitors.json and festivals.json. What is remembered (Town::story):
 * done {wish: day}, seen {event: day}, unions {two breaths that met: day}, steps {step: day}, first {step: day it was first shown}, visits {visitor: how often}, came {visitor: day},
 * elders {elder: day of the last wish}, next {kind, key}: what the evening letter promised, today {what happened, for the letter}, ready: prepared for the festival, called: the sweep was sent for, night: 1 everything is ready for the Night of the Four Breaths, 2 it was held.
 * Calling (the words are in data/lessons.json): taught {calling: day}, used {calling: day of the first time}, met {two breaths that met by calling: day}, old {folk: day its neighbor was met}, jars {note: day it was found}, teaching {calling, stage, since}, opened {n, day}: how much is open, and since when. */
namespace nefes
{
Sky Town::skyAt(double when) const
{
	if (winter)
	{
		const Weather w = weatherAt(seed, when, hardness);
		return w.rain > .2f ? Sky::Yagis : w.wind < .12f && w.sun < .4f ? Sky::Sis : w.sun < .5f ? Sky::Bulut : Sky::Acik;
	}
	const int part = int(when * 3 + 1e-6), d = part / 3;
	if (part < 3) return Sky::Acik;
	if (d % 20 == 15) return Sky::Yagis;                            // the first day of winter: snow
	if (d % 5 == 4 && part % 3) return Sky::Acik;                   // festivals
	static const float share[4][3] = { { .45f, .7f, .9f }, { .75f, .9f, .97f }, { .4f, .65f, .85f }, { .35f, .55f, .9f } };
	Dice own(seed * 2654435761u + uint32_t(part) * 40503u);
	own.next(); own.next();
	const float u = own.unit();
	const float* s = share[d / 5 % 4];
	return u < s[0] ? Sky::Acik : u < s[1] ? Sky::Bulut : u < s[2] ? Sky::Yagis : Sky::Sis;
}

static const char* const SkyIds[4] = { "acik", "bulut", "yagis", "sis" };
static const char* const Elders[4] = { "orukan", "nuvali", "dumae", "pemso" };
constexpr size_t MostWishes = 5;
constexpr float Near = 9;                                               // tiles: "close to the house"

// ---- words
using Words = std::vector<std::pair<std::string, std::string>>;

/** Puts the words into their {places}, with a capital where a sentence begins. */
static std::string fill(const std::string& text, const Words& words)
{
	std::string o;
	for (size_t i = 0; i < text.size(); ++i)
	{
		const size_t end = text[i] == '{' ? text.find('}', i) : std::string::npos;
		if (end == std::string::npos) { o += text[i]; continue; }
		const std::string mark = text.substr(i + 1, end - i - 1), name = mark.substr(0, mark.find(':'));
		const size_t before = o.find_last_not_of(' ');
		const bool begins = before == std::string::npos || std::string_view(".?!\n").find(o[before]) != std::string_view::npos || o.ends_with("“");
		for (const auto& [k, v] : words) if (k == name) { const std::string word = name == mark ? v : ended(v, mark.substr(name.size() + 1)); o += begins ? raised(word) : word; break; }
		i = end;
	}
	return o;
}
/** A good in the middle of a sentence: "flour", "pearls", for a single one "pearl". What was found at the bench keeps its capitals. */
static std::string matter(const Town& t, int good, float n = 2)
{
	const Good& g = t.defs->goods[size_t(good)];
	const Json& many = t.defs->file("story")["words"]["many"][g.id];
	return n > 1 && many.kind == Json::String ? many.str() : g.compound >= 0 ? g.name : lowered(g.name);
}
static std::string amounts(const Town& t, const std::vector<Amount>& all)
{
	std::string s;
	for (const Amount& a : all) s += (s.empty() ? "" : ", ") + std::to_string(int(a.n)) + " " + matter(t, a.good, a.n);
	return s;
}
/** "a lantern", "a pot of tea" */
static std::string oneOf(const Town& t, int blueprint)
{
	const Blueprint& b = t.craft->blueprints[size_t(blueprint)];
	const Json& one = t.defs->file("story")["words"]["one"][b.id];
	return one.kind == Json::String ? one.str() : tr(std::string_view("AEIOU").find(b.name[0]) == std::string_view::npos ? "a {0}" : "an {0}", lowered(b.name));
}
static const std::string& anyOf(Dice& d, const Json& j) { return j.kind == Json::Array ? j[size_t(d.below(int(j.size())))].str() : j.str(); }
std::string inWords(size_t n)
{
	static const char* const small[] = { "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve" };
	return n <= 12 ? tr(small[n]) : std::to_string(n);
}

// ---- what is remembered
static Json& in(Json& o, const char* key)
{
	for (auto& [k, v] : o.fields) if (k == key) return v;
	o.set(key, Json::object());
	return o.fields.back().second;
}
/** One after another, beginning anywhere: nothing is said twice before everything has been said. */
static const std::string& turn(Town& t, const std::string& key, const Json& j)
{
	if (j.kind != Json::Array || !j.size()) return j.str();
	Json& said = in(t.story, "said");
	const int at = said.has(key) ? said[key].whole() + 1 : t.dice.below(int(j.size()));
	said.set(key, at % int(j.size()));
	return j[size_t(at) % j.size()].str();
}
static void note(Town& t, const char* what, const std::string& key) { in(t.story, what).set(key, t.day); }
static double since(const Town& t, const char* what, std::string_view key) { const Json& j = t.story[what][key]; return j.kind == Json::Null ? -1 : t.day - j.number; }
static void today(Town& t, const char* what, const std::string& word) { Json& j = in(in(t.story, "today"), what); if (j.kind != Json::Array) j = Json::array(); j.push(word); }

static const Json& entry(const Json& all, std::string_view key)
{
	static const Json none;
	for (const Json& j : all.list) if (j["key"].str() == key) return j;
	return none;
}
static const Json& wishEntry(const Town& t, std::string_view key)
{
	if (const Json& j = entry(t.defs->file("story")["wishes"], key); j.size()) return j;
	for (const Json& f : t.defs->file("festivals").list) if (const Json& j = entry(f["wishes"], key); j.size()) return j;
	return entry(t.defs->file("wishes"), key);
}

static int callingOf(const Town& t, std::string_view id) { for (size_t i = 0; i < t.defs->callings.size(); ++i) if (t.defs->callings[i].id == id) return int(i); return -1; }

static const Json& bondSource(const Town& t, int folk) { return t.defs->file("story")["sources"][FolkIds[folk]]; }

// ---- looking at the town
static const Building* standing(const Town& t, int def) { for (const Building& b : t.buildings) if (b.def == def && b.built >= 1) return &b; return nullptr; }
static const Building* homeOf(const Town& t, int person)
{
	for (const Person& p : t.people) if (p.id == person) { for (const Building& b : t.buildings) if (b.id == p.home) return &b; }
	return nullptr;
}
static bool close(const Town& t, const Building& a, const Building* home, float tiles)
{
	if (!home) return false;
	const auto mid = [&](const Building& b) { const BuildingDef& d = t.def(b); return std::pair<float, float>{ b.x + Town::width(d, b.turn) / 2.f, b.y + Town::depth(d, b.turn) / 2.f }; };
	const auto [x, y] = mid(a);
	const auto [u, v] = mid(*home);
	return std::hypot(x - u, y - v) <= tiles;
}
static int count(const Town& t, const Wish& w)
{
	int n = 0;
	for (const Building& b : t.buildings)
		n += b.built >= 1 && (w.building >= 0 ? b.def == w.building : t.def(b).kind == w.kind) && (w.near <= 0 || (close(t, b, homeOf(t, w.person), w.near) && (w.other < 0 || close(t, b, homeOf(t, w.other), w.near))));
	return n;
}
static bool pathAt(const Town& t, const Building* b)
{
	if (!b) return false;
	const int w = Town::width(t.def(*b), b->turn), d = Town::depth(t.def(*b), b->turn);
	for (int y = b->y - 1; y <= b->y + d; ++y) for (int x = b->x - 1; x <= b->x + w; ++x) if (Land::inside(x, y) && t.path[Land::at(x, y)]) return true;
	return false;
}
/** Whether a workplace of the valley makes it; `open`: one that can be built already. */
static bool homemade(const Town& t, int good, bool open)
{
	for (size_t i = 0; i < t.defs->buildings.size(); ++i)
		if (!open || t.openBuildings[i]) for (const Recipe& r : t.defs->buildings[i].recipes) for (const Amount& o : r.out) if (o.good == good) return true;
	return false;
}
/** Whether the town can come by it: it lies in the store, an open workplace makes it, or the book speaks of it and of nothing in it that is out of reach. */
static bool within(const Town& t, const Amount& a)
{
	if (t.store[size_t(a.good)] >= a.n) return true;
	if (const int c = t.defs->goods[size_t(a.good)].compound; c >= 0)
	{
		const std::vector<Amount>& of = t.craft->compounds[size_t(c)].sample.mix;
		return (t.foundCompounds[size_t(c)] || (t.chapter > 1 && t.craft->hinted(c, t.bond))) && std::all_of(of.begin(), of.end(), [&](const Amount& x) { return within(t, x); });
	}
	return homemade(t, a.good, true);
}
/** Whatever is asked for can be had: the goods, and those the building costs. */
static bool within(const Town& t, const Json& e)
{
	for (const auto& [k, v] : e["goods"].fields) if (const int g = t.defs->good(k); g >= 0 && !within(t, Amount{ g, v.num() })) return false;
	if (const int c = t.craft->compound(e["compound"].str()); c >= 0 && !within(t, Amount{ t.craft->compounds[size_t(c)].good, 1 })) return false;
	if (const int b = t.defs->building(e["build"].str()); b >= 0) for (const Amount& a : t.defs->buildings[size_t(b)].cost) if (!within(t, a)) return false;
	return true;
}
/** The building an item belongs into, or -1: only the hearts of the monuments have one. */
static int seatOf(const Town& t, int blueprint) { return blueprint < 0 ? -1 : t.defs->building(t.craft->blueprints[size_t(blueprint)].monument); }
/** The least quality of a grade: 1 journeyman's, 2 master's, 3 a masterpiece. */
static float grade(int rank)
{
	for (int q = 1; q <= 100; ++q) if (std::string_view(gradeOf(float(q))) != gradeOf(float(q - 1)) && --rank == 0) return float(q);
	return 0;
}

/** The conditions of the data files. `at`: the moment they are asked for, which may be tomorrow. */
static bool meets(const Town& t, const Json& when, double at)
{
	for (const auto& [k, v] : when.fields)
	{
		int n = 0;
		bool ok = false;
		if (k == "built") { ok = true; if (v.kind == Json::String) ok = standing(t, t.defs->building(v.str())); for (const Json& j : v.list) ok = ok && standing(t, t.defs->building(j.str())); }
		else if (k == "homes" || k == "works" || k == "decor") { for (const Building& b : t.buildings) n += b.built >= 1 && t.def(b).kind == (k == "homes" ? "ev" : k == "works" ? "is" : "sus"); ok = n >= v.whole(); }
		else if (k == "path") ok = std::count_if(t.path.begin(), t.path.end(), [](uint8_t p) { return p > 0; }) >= v.whole();
		else if (k == "people") ok = int(t.people.size()) >= v.whole();
		else if (k == "fewer") ok = int(t.people.size()) < v.whole();
		else if (k == "items") ok = int(t.items.size()) >= v.whole();
		else if (k == "shown") ok = std::any_of(t.items.begin(), t.items.end(), [](const Item& i) { return i.building >= 0; });
		else if (k == "pattern") ok = std::any_of(t.buildings.begin(), t.buildings.end(), [](const Building& b) { return b.pattern >= 0; });
		else if (k == "union") ok = std::any_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.built >= 1 && b.unity != Union::None && (v.kind != Json::String || v.str() == UnionIds[int(b.unity)]); });
		else if (k == "visits") { for (const auto& [who, often] : t.story["visits"].fields) n += (v.kind != Json::String || who == v.str()) * often.whole(); ok = n >= v.whole(1); }
		else if (k == "wishes") ok = int(t.story["done"].size()) >= v.whole();
		else if (k == "compounds") ok = std::count(t.foundCompounds.begin(), t.foundCompounds.end(), uint8_t(1)) >= v.whole();
		else if (k == "chapter") ok = t.chapter >= v.whole();
		else if (k == "before") ok = t.chapter < v.whole();
		else if (k == "day") ok = at >= v.number;
		else if (k == "late") ok = int(at) % 5 >= v.whole();        // so many days into the season
		else if (k == "season") ok = int(at / 5) % 4 == v.whole();
		else if (k == "sky") ok = v.str() == SkyIds[int(t.skyAt(at))];
		else if (k == "source") { for (int f = 0; f < 4; ++f) ok = ok || (t.source[size_t(f)] && v.str() == FolkIds[f]); }
		else if (k == "bond") { ok = true; for (const auto& [f, much] : v.fields) for (int i = 0; i < 4; ++i) if (f == FolkIds[i]) ok = ok && t.bond[size_t(i)] >= much.num(); }
		else if (k == "folk") ok = std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.elder.empty() && FolkIds[int(p.folk)] == v.str(); });
		else if (k == "steps") ok = t.story["steps"].has(v.str());
		else if (k == "called") ok = t.story["called"].yes();
		else if (k == "knows") ok = t.story["taught"].has(v.str());
		else if (k == "done" || k == "seen")                        // {"key": days ago}
		{
			ok = true;
			for (const auto& [key, days] : v.fields) { const Json& j = t.story[k][key]; ok = ok && j.kind != Json::Null && std::floor(at) - std::floor(j.number) >= days.num(); }
		}
		if (!ok) return false;
	}
	return true;
}
/** Somebody this entry is for: the elder `who`, or anybody who lives here, of the right folk and nature, and who has no wish open. */
static const Person* somebody(Town& t, const Json& e, int notId = -1)
{
	std::vector<const Person*> all;
	for (const Person& p : t.people)
	{
		if (p.id == notId || std::any_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return w.person == p.id; })) continue;
		if (e.has("who") ? p.elder == e["who"].str() : p.elder.empty() && p.home >= 0 && (!e.has("folk") || e["folk"].str() == FolkIds[int(p.folk)]) && (!e.has("nature") || e["nature"].str() == p.nature) && (!e["child"].yes() || p.look == 2)) all.push_back(&p);
	}
	return all.empty() ? nullptr : all[size_t(t.dice.below(int(all.size())))];
}
static const Person* friendOf(const Town& t, const Person& p) { for (const Person& q : t.people) if (q.id == p.friendId && q.home >= 0) return &q; return nullptr; }

// ---- giving and telling
static void post(Town& t, const std::string& title, const std::string& text) { t.letters.push_back({ int(t.day), title, text }); t.notices.push_back({ Notice::Letter, title, text }); }
static void cheer(Town& t, float much) { for (Person& p : t.people) p.joy = std::clamp(p.joy + much, 0.f, 100.f); }
static void openBuilding(Town& t, int i) { if (i >= 0 && !t.openBuildings[size_t(i)]) t.openBuildings[size_t(i)] = 1, t.notices.push_back({ Notice::Unlock, tr("New building: {0}", t.defs->buildings[size_t(i)].name), t.defs->buildings[size_t(i)].note }); }
static void openBlueprint(Town& t, int i) { if (i >= 0 && !t.openBlueprints[size_t(i)]) t.openBlueprints[size_t(i)] = 1, t.notices.push_back({ Notice::Unlock, tr("New blueprint: {0}", t.craft->blueprints[size_t(i)].name), t.craft->blueprints[size_t(i)].note }); }
/** gives {good: n}, joy, bonds {folk: n}: what any entry may bring. Answers with a paragraph on the goods, if there are any. */
static std::string bring(Town& t, const Json& e, float times = 1)
{
	std::vector<Amount> goods;
	for (const auto& [k, v] : e["gives"].fields)
		if (const int g = t.defs->good(k); g >= 0)
		{
			const float n = std::round(v.num() * times);
			t.store[size_t(g)] += n; t.seenGoods[size_t(g)] = 1;
			goods.push_back({ g, n });
		}
	if (e.has("joy")) cheer(t, e["joy"].num() * times);
	for (const auto& [k, v] : e["bonds"].fields) for (int f = 0; f < 4; ++f) if (k == FolkIds[f]) t.closer(f, v.num() * times);
	return goods.empty() ? std::string() : "\n\n" + tr("Into the storehouse: {0}.", amounts(t, goods));
}

// ---- wishes
static std::string graded(float quality) { return tr(quality >= grade(3) ? "a {0}" : "{0} or better", gradeOf(quality)); }
/** One line for the card: exactly what is asked. */
static std::string needOf(const Town& t, const Wish& w)
{
	std::string s = amounts(t, w.goods);
	for (const Amount& a : w.goods) if (const int c = t.defs->goods[size_t(a.good)].compound; c >= 0 && !t.foundCompounds[size_t(c)]) s += ". " + tr("The notebook has a hint");
	if (w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0)
	{
		s = w.blueprint >= 0 ? t.craft->blueprints[size_t(w.blueprint)].name : tr("Anything");
		for (size_t i = 0; i < w.traits.size(); ++i) s += (i ? i + 1 == w.traits.size() ? tr(" or ") : ", " : " ") + lowered(t.craft->traits[size_t(w.traits[i])].name);
		if (w.compound >= 0) s = tr("{0} with {1} in it", s, t.craft->compounds[size_t(w.compound)].name);
		if (w.quality > 0) s += ", " + graded(w.quality);
	}
	if (w.buildings > 0)
	{
		s = tr(w.buildings > 1 ? "{0} {1}s" : "{1}", w.buildings, w.building >= 0 ? t.defs->buildings[size_t(w.building)].name : std::string(w.buildings > 1 ? "decoration" : "Decoration"));
		if (w.near > 0) s = tr(w.other >= 0 ? "{0} near both houses" : "{0} near their house", s);
	}
	if (w.unity != Union::None) s = tr("{0} around their house", std::array<const char*, 8>{ "", "Steam: fire and water", "Emberstone: fire and earth", "Spark: fire and air", "Bounty: water and earth", "Mist: water and air", "Echo: earth and air", "Four Breaths: all of them" }[size_t(w.unity)]);
	if (w.path) s = "A path to their door";
	if (w.calling >= 0) s = fill(t.defs->file("lessons")["words"]["need"].str(), { { "cagri", t.defs->callings[size_t(w.calling)].name } });
	if (!w.festival.empty() && s.empty()) s = "Come back to this card on the day of the festival";
	return s;
}
/** The things one of the endless wishes asks for: what the town has or can make, chosen now. False: nothing suits. */
static bool choose(Town& t, const Json& pick, Wish& w, Words& words)
{
	std::vector<int> all;
	const auto wanted = [](const Json& list, const std::string& id) { return std::any_of(list.list.begin(), list.list.end(), [&](const Json& j) { return j.str() == id; }); };
	if (pick.has("good"))
	{
		for (size_t i = 0; i < t.defs->goods.size(); ++i) if (wanted(pick["good"], t.defs->goods[i].id) && within(t, Amount{ int(i), pick["n"].num(4) })) all.push_back(int(i));
		if (all.empty()) return false;
		w.goods.push_back({ all[size_t(t.dice.below(int(all.size())))], pick["n"].num(4) });
		words.emplace_back("mal", matter(t, w.goods[0].good));
	}
	else if (pick.has("call"))
	{
		for (const Json& j : pick["call"].list) if (t.story["taught"].has(j.str())) all.push_back(callingOf(t, j.str()));
		if (all.empty()) return false;
		w.calling = all[size_t(t.dice.below(int(all.size())))];
	}
	else if (pick.has("item"))
	{
		for (size_t i = 0; i < t.craft->blueprints.size(); ++i) if (t.openBlueprints[i] && wanted(pick["item"], t.craft->blueprints[i].id)) all.push_back(int(i));
		if (all.empty()) return false;
		w.blueprint = all[size_t(t.dice.below(int(all.size())))];
		words.emplace_back("esya", oneOf(t, w.blueprint));
	}
	else if (pick.has("trait"))
	{
		for (size_t i = 0; i < t.foundTraits.size(); ++i) if (t.foundTraits[i]) all.push_back(int(i));
		if (all.empty()) return false;
		w.traits.push_back(all[size_t(t.dice.below(int(all.size())))]);
		words.emplace_back("sifat", lowered(t.craft->traits[size_t(w.traits[0])].name));
	}
	else
	{
		for (size_t i = 0; i < t.foundCompounds.size(); ++i) if (t.foundCompounds[i]) all.push_back(int(i));
		if (all.empty()) return false;
		w.compound = all[size_t(t.dice.below(int(all.size())))];
		words.emplace_back("bilesik", t.craft->compounds[size_t(w.compound)].name);
	}
	return true;
}
/** Whether it asks for something nobody here has made yet. */
static bool untried(const Town& t, const Json& e)
{
	const auto shadow = [&](int c) { return c >= 0 && !t.foundCompounds[size_t(c)]; };
	if (shadow(t.craft->compound(e["compound"].str()))) return true;
	for (const auto& [k, n] : e["goods"].fields) if (shadow(t.craft->compound(k))) return true;
	const int b = t.craft->blueprint(e["make"].str());
	return b >= 0 && std::none_of(t.items.begin(), t.items.end(), [&](const Item& i) { return i.blueprint == b; });
}
/** Whether this calling can come as far as their door: a brook begins on water, a stone where one lies. */
static bool reaches(const Town& t, int calling, const Building* home)
{
	if (!home) return false;
	const CallingDef& c = t.defs->callings[size_t(calling)];
	const float far = c.length * .8f;
	if (c.id == "tas_kaldir") return std::any_of(t.land.plants.begin(), t.land.plants.end(), [&](const Plant& p) { return !p.gone && std::hypot(p.x - float(home->x), p.y - float(home->y)) < far && stone(p); });
	if (c.id != "su_cek") return true;
	for (int y = home->y - int(far); y <= home->y + int(far); ++y) for (int x = home->x - int(far); x <= home->x + int(far); ++x) if (Land::inside(x, y) && t.land.wet(x, y) && t.land.abyss(float(x), float(y)) < 0 && std::hypot(float(x - home->x), float(y - home->y)) < far) return true;
	return false;
}
/** Puts the wish of this entry on the list. False: nobody is there for it, or what it asks for is out of reach. */
static bool ask(Town& t, const Json& e, bool story)
{
	const Person* p = somebody(t, e);
	if (!p || t.wishes.size() >= MostWishes) return false;
	Wish w;
	Words words{ { "ad", p->name } };
	w.person = p->id; w.key = e["key"].str(); w.story = story; w.born = t.day; w.bond = e["bond"].num(story ? 4 : 2);
	if (e["friend"].yes())
	{
		const Person* q = friendOf(t, *p);
		if (!q) q = somebody(t, Json::object(), p->id);
		// One building can only be near both if they are neighbours.
		if (const Building* h = homeOf(t, p->id); e["near"].yes() && !(q && close(t, *homeOf(t, q->id), h, Near)))
		{
			std::vector<const Person*> around;
			for (const Person& o : t.people) if (const Building* b = homeOf(t, o.id); b && b != h && close(t, *b, h, Near)) around.push_back(&o);
			q = around.empty() ? nullptr : around[size_t(t.dice.below(int(around.size())))];
		}
		if (!q) return false;
		w.other = q->id; words.emplace_back("dost", q->name);
	}
	for (const auto& [k, v] : e["goods"].fields) if (const int g = t.defs->good(k); g >= 0) w.goods.push_back({ g, v.num() });
	if (!story && !within(t, e)) return false;
	for (const Json& j : e["traits"].list) if (const int i = t.craft->trait(j.str()); i >= 0) w.traits.push_back(i);
	w.blueprint = t.craft->blueprint(e["make"].str());
	if (!story && w.blueprint >= 0 && !t.openBlueprints[size_t(w.blueprint)]) return false;
	w.compound = t.craft->compound(e["compound"].str()); w.quality = grade(e["quality"].whole());
	w.building = t.defs->building(e["build"].str()); w.kind = e["kind"].str(); w.buildings = w.building >= 0 || !w.kind.empty() ? e["count"].whole(1) : 0;
	w.near = e["near"].yes() ? Near : 0; w.path = e["path"].yes(); w.festival = e["festival"].str(); w.calling = callingOf(t, e["call"].str());
	for (int i = 1; i < 8; ++i) if (e["union"].str() == UnionIds[i]) w.unity = Union(i);
	if (e.has("pick") && !choose(t, e["pick"], w, words)) return false;
	if (w.calling >= 0 && (!t.story["taught"].has(t.defs->callings[size_t(w.calling)].id) || !reaches(t, w.calling, homeOf(t, w.person)))) return false;
	if (w.calling >= 0) words.emplace_back("cagri", t.defs->callings[size_t(w.calling)].name);
	w.title = fill(e["title"].str(), words); w.text = fill(e["text"].str(), words); w.thanks = fill(anyOf(t.dice, e["thanks"]), words); w.need = needOf(t, w);
	if (!story && w.goods.empty() && storyCan(t, w)) return false;       // it is there already: nothing to wish for
	w.id = t.nextId++;
	// Whatever is asked for can be had.
	openBuilding(t, w.building);
	openBlueprint(t, w.blueprint);
	if (untried(t, e)) t.story.set("lesson", t.day);
	t.notices.push_back({ Notice::WishNew, w.title, w.text, -1, w.person, p->x, p->y });
	t.wishes.push_back(std::move(w));
	return true;
}
/** A monument or what belongs into it. */
static bool great(const Town& t, int building, int blueprint) { return (building >= 0 && t.defs->buildings[size_t(building)].kind == "anit") || seatOf(t, blueprint) >= 0; }
static bool great(const Town& t, const Json& e) { return great(t, t.defs->building(e["build"].str()), t.craft->blueprint(e["make"].str())); }
/** The next wish of an elder that may come now, or nothing. A chain goes in order, one wish a day; the great works come one after another, unless one of them takes long. */
static const Json& nextOf(const Town& t, const char* elder, double at)
{
	static const Json none;
	const Json& last = t.story["elders"][elder];
	if (last.kind != Json::Null && at - std::floor(last.number) < 1.29) return none;       // the next morning at seven
	for (const Json& e : t.defs->file("story")["wishes"].list)
		if (e["who"].str() == elder && !t.story["done"].has(e["key"].str()))
			return meets(t, e["when"], at) && within(t, e) && std::none_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return w.key == e["key"].str() || (e.has("build") && great(t, e) && at - w.born < 4 && great(t, w.building, w.blueprint)); }) ? e : none;
	return none;
}
/** Elders: two of them ask at a time, more only while old wishes lie about. The heart of a monument that stands comes first, then another monument, then the one who has waited longest. */
static bool askElder(Town& t)
{
	int now = 0;
	for (const Wish& w : t.wishes) now += w.story && t.day - w.born < 2;
	if (now >= 2 || std::count_if(t.wishes.begin(), t.wishes.end(), [](const Wish& w) { return w.story; }) >= 4) return false;
	const Json* best = nullptr;
	double waited = -1;
	for (const char* who : Elders)
	{
		const Json& e = nextOf(t, who, t.day), &last = t.story["elders"][who];
		const double w = (last.kind == Json::Null ? 1e6 : t.day - last.number) + (e.size() && great(t, e) ? e.has("make") ? 2e7 : 1e7 : 0);
		if (e.size() && w > waited) best = &e, waited = w;
	}
	return best && ask(t, *best, true);
}
/** Everybody else, and the endless wishes. The same one does not come again for a long time, except when there is no other (`soon`). */
static bool askSomebody(Town& t, bool soon = false)
{
	std::vector<const Json*> all, once, lesson;
	const bool ready = soon || t.day - t.story["lesson"].num(-1) >= 1;
	for (const Json& e : t.defs->file("wishes").list)
	{
		if (std::any_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return w.key == e["key"].str(); })) continue;
		const double ago = std::max(since(t, "done", e["key"].str()), since(t, "asked", e["key"].str()));
		const bool twice = t.story["asked"].has(e["key"].str()) || t.story["done"].has(e["key"].str());
		if ((twice && (!e["again"].num() || (!soon && ago < e["again"].num()))) || !meets(t, e["when"], t.day)) continue;
		if (untried(t, e)) { if (ready) lesson.push_back(&e); }
		else (e["again"].num() ? all : once).push_back(&e);
	}
	// One thing a day that nobody has made yet. What was written for once mostly comes before the endless ones.
	std::vector<const Json*> *const first = t.dice.unit() < .8f ? &once : &all, *const then = first == &once ? &all : &once;
	for (std::vector<const Json*>* from : { &lesson, first, then })
		while (!from->empty())
		{
			const size_t i = size_t(t.dice.below(int(from->size())));
			if (ask(t, *(*from)[i], false)) { note(t, "asked", (*(*from)[i])["key"].str()); return true; }
			from->erase(from->begin() + long(i));
		}
	return !soon && t.wishes.empty() && askSomebody(t, true);
}
/** A wish nobody had time for settles itself after some days; nobody minds. */
static void settleOld(Town& t)
{
	for (size_t i = t.wishes.size(); i-- > 0;)
	{
		const Wish& w = t.wishes[i];
		if (w.story || t.day - w.born < 5) continue;
		if (const Person* p = t.person(w.person)) t.notices.push_back({ Notice::Say, w.title, fill(anyOf(t.dice, t.defs->file("letters")["settled"]), { { "ad", p->name } }), -1, p->id });
		t.wishes.erase(t.wishes.begin() + long(i));
	}
}
static void topUp(Town& t, size_t want)
{
	settleOld(t);
	auto any = [&](auto&& f) { return std::any_of(t.wishes.begin(), t.wishes.end(), f); };
	want += any([&](const Wish& w) { return w.story && t.day - w.born >= 2; });               // a long task is no reason to fall silent
	while (t.wishes.size() < want)
	{
		const bool elder = any([](const Wish& w) { return !w.story; }) || !any([&](const Wish& w) { return w.story && t.day - w.born < 2; });
		if (!(elder ? askElder(t) || askSomebody(t) : askSomebody(t) || askElder(t))) return;
	}
}

// ---- the sources and the chapters
static void awaken(Town& t, int folk, const Building& monument)
{
	const Json& s = bondSource(t, folk);
	t.source[size_t(folk)] = true;
	++t.version;
	t.closer(folk, 15);
	cheer(t, 12);
	t.notices.push_back({ Notice::Source, s["title"].str(), s["text"].str(), monument.id, -1, monument.x + 2.5f, monument.y + 2.5f });
	t.letters.push_back({ int(t.day), s["title"].str(), s["text"].str() });
	today(t, "source", s["title"].str());
}
/** Steps that were taken, monuments that have got their heart, and whether a chapter ends. */
static void lookAround(Town& t)
{
	for (int f = 0; f < 4; ++f)
		if (const Building* m = t.source[size_t(f)] ? nullptr : standing(t, t.defs->building(bondSource(t, f)["building"].str())))
			if (const Item* i = t.item(m->show); i && seatOf(t, i->blueprint) == m->def && i->quality >= grade(3)) awaken(t, f, *m);
	for (const Wish& w : t.wishes)                                               // put there by hand: that is as good as given
		if (const Building* m = standing(t, seatOf(t, w.blueprint)))
			if (const Item* i = t.item(m->show); i && storyFits(t, w, *i)) { storyFulfil(t, w.id, i->id); return; }
	const Json& story = t.defs->file("story");
	// The first time two breaths meet, each pair once.
	for (const Building& b : t.buildings)
		if (const char* id = UnionIds[int(b.unity)]; b.built >= 1 && b.unity != Union::None && !t.story["unions"].has(id))
		{
			note(t, "unions", id);
			const Json& u = story["unions"][id];
			t.notices.push_back({ Notice::Discovery, u["title"].str(), fill(u["text"].str(), { { "yapi", t.def(b).name } }), b.id, -1, b.x + 1.5f, b.y + 1.5f });
		}
	bool shown = false;
	for (const Json& s : story["steps"].list)
	{
		const std::string& key = s["key"].str();
		if (t.story["steps"].has(key)) continue;
		if (meets(t, s["when"], t.day))
		{
			note(t, "steps", key);
			const std::string got = bring(t, s);
			if (s.has("thanks")) t.notices.push_back({ Notice::Say, s["title"].str(), s["thanks"].str() + got });
		}
		else if (!shown) { shown = since(t, "first", key) < 2; if (!t.story["first"].has(key)) note(t, "first", key); }
	}
	const Json& chapters = story["chapters"];
	const int awake = int(std::count(t.source.begin(), t.source.end(), true));
	const int now = t.story["night"].whole() == 2 ? 6 : t.chapter == 1 && !meets(t, chapters[1]["when"], t.day) ? 1 : 2 + std::min(awake, 3);
	if (now <= t.chapter) return;
	t.chapter = now;
	const Json& c = chapters[size_t(now - 1)];
	const std::string got = bring(t, c);
	post(t, c["title"].str(), c["text"].str() + got);
}

bool storyFits(const Town&, const Wish& w, const Item& i)
{
	if (w.blueprint < 0 && w.traits.empty() && w.compound < 0) return false;
	if ((w.blueprint >= 0 && i.blueprint != w.blueprint) || i.quality < w.quality) return false;
	if (!w.traits.empty() && std::none_of(w.traits.begin(), w.traits.end(), [&](int k) { return std::find(i.traits.begin(), i.traits.end(), k) != i.traits.end(); })) return false;
	return w.compound < 0 || std::any_of(i.parts.begin(), i.parts.end(), [&](const Substance& s) { return s.compound == w.compound; });
}
/** Everything but the item. */
static std::string lacks(const Town& t, const Wish& w)
{
	for (const Amount& a : w.goods) if (const float has = t.store[size_t(a.good)]; has < a.n)
	{
		const auto& needs = t.defs->file("needs").fields;
		const bool liked = std::any_of(needs.begin(), needs.end(), [&](const auto& need) { return need.second["goods"].has(t.defs->goods[size_t(a.good)].id); });
		return tr("Not enough {0} in the storehouse.", matter(t, a.good)) + (liked && has >= 1 ? " " + tr("Everyone is leaving that shelf alone until there is. It's hard for them.") : "");
	}
	if ((w.near > 0 || w.path || w.unity != Union::None || w.calling >= 0) && !homeOf(t, w.person)) return "They need a house first.";
	if (w.buildings > 0 && count(t, w) < w.buildings) return w.near > 0 ? w.other >= 0 ? "Nothing like that near both houses yet." : w.buildings > 1 ? "Not enough of them near their house yet." : "Nothing like that near their house yet." : w.buildings > 1 ? "Not all of them stand yet." : "That isn't built yet.";
	if (w.path && !pathAt(t, homeOf(t, w.person))) return "There's no path to their door yet.";
	if (w.unity != Union::None) if (const Union u = homeOf(t, w.person)->unity; u != w.unity && u != Union::Four) return "Those breaths don't meet at their house yet.";
	if (w.calling >= 0) return fill(t.defs->file("lessons")["words"]["no"].str(), { { "cagri", t.defs->callings[size_t(w.calling)].name } });
	if (!w.festival.empty() && (t.festival.empty() || (w.festival != "*" && w.festival != t.festival))) return "That has to wait for the festival.";
	if (const int seat = seatOf(t, w.blueprint); seat >= 0 && !standing(t, seat)) return tr("Build the {0} first. That's where it goes.", t.defs->buildings[size_t(seat)].name);
	return {};
}
static bool wantsItem(const Wish& w) { return w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0; }

float storyAsks(const Town& t, int good)
{
	float n = 0;
	const auto add = [&](const std::vector<Amount>& all, int times) { for (const Amount& a : all) if (a.good == good) n += a.n * float(times); };
	for (const Wish& w : t.wishes) { add(w.goods, 1); if (w.building >= 0) add(t.defs->buildings[size_t(w.building)].cost, std::max(0, w.buildings - count(t, w))); }
	return n;
}
bool storyCan(const Town& t, const Wish& w)
{
	return lacks(t, w).empty() && (!wantsItem(w) || std::any_of(t.items.begin(), t.items.end(), [&](const Item& i) { return i.building < 0 && i.person < 0 && storyFits(t, w, i); }));
}
std::string storyFulfil(Town& t, int id, int itemId)
{
	const auto at = std::find_if(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return w.id == id; });
	if (at == t.wishes.end()) return "This wish is gone.";
	if (const std::string no = lacks(t, *at); !no.empty()) return no;
	const Wish w = *at;
	const Json& e = wishEntry(t, w.key);
	const Building* const seat = standing(t, seatOf(t, w.blueprint));
	Item* gift = wantsItem(w) ? t.item(itemId) : nullptr;
	if (wantsItem(w))
	{
		if (!gift) return "That takes a piece from your bench.";
		if (gift->person >= 0 || (gift->building >= 0 && !(seat && gift->building == seat->id))) return "That piece already has a home.";
		if (!storyFits(t, w, *gift)) return gift->quality < w.quality && (w.blueprint < 0 || gift->blueprint == w.blueprint) ? tr("Nice, but it has to be {0}.", graded(w.quality)) : "Nice, but that's not what they asked for.";
	}
	for (const Amount& a : w.goods) t.store[size_t(a.good)] -= a.n;
	if (gift && !seat) gift->person = w.person;
	if (gift && seat)
	{
		Building* m = t.building(seat->id);
		if (Item* old = t.item(m->show)) old->building = -1;
		m->show = gift->id; gift->building = m->id;
	}
	t.wishes.erase(std::find_if(t.wishes.begin(), t.wishes.end(), [&](const Wish& o) { return o.id == id; }));

	note(t, "done", w.key);
	const Person* p = t.person(w.person);
	const std::string got = bring(t, e);
	t.notices.push_back({ Notice::WishDone, w.title, w.thanks + got, -1, w.person, p ? p->x : -1, p ? p->y : -1 });
	for (Person& q : t.people) if (q.id == w.person || q.id == w.other) q.joy = std::min(100.f, q.joy + 20), q.thought = w.thanks;
	if (p) { t.closer(int(p->folk), w.bond); today(t, "wish", p->name); }
	if (p && !p->elder.empty() && w.story) note(t, "elders", p->elder);
	if (e.has("letter")) post(t, e["letter"]["title"].str(), e["letter"]["text"].str());
	if (e["ready"].yes()) t.story.set("ready", t.story["ready"].whole() + 1);
	if (e["night"].yes()) t.story.set("night", 1);
	lookAround(t);
	topUp(t, 2);
	return {};
}

// ---- what comes from outside
static void visit(Town& t, const Json& e, bool last)
{
	const std::string& key = e["key"].str();
	const int n = t.story["visits"][key].whole();
	const Json& now = last ? e["last"] : size_t(n) < e["visits"].size() ? e["visits"][size_t(n)] : e["again"][size_t(t.dice.below(int(e["again"].size())))];
	in(t.story, "visits").set(key, n + 1);
	note(t, "came", key);
	Visitor v;
	v.key = key; v.name = e["name"].str(); v.text = now["text"].str(); v.here = true; v.leaves = float(std::floor(t.day) + 21 / 24.);
	const auto list = [&](const char* what) { std::vector<Amount> all; for (const auto& [k, a] : (now.has(what) ? now : e)[what].fields) if (const int g = t.defs->good(k); g >= 0) all.push_back({ g, a.num() }); return all; };
	v.brings = list("brings"); v.wants = list("wants");
	t.visitor = v;
	const std::string got = bring(t, now);
	t.notices.push_back({ Notice::Visitor, v.name, v.text + got });
	today(t, "visitor", v.name);
}
/** How long the valley has been waiting for what this one carries: days over six without it, over two if none is left, for all the things no workplace here makes. */
static double missed(const Town& t, const Json& e, double at)
{
	double days = 0;
	for (const auto& [k, n] : e["brings"].fields)
	{
		const int g = t.defs->good(k);
		if (homemade(t, g, false)) continue;
		double last = 0;
		for (const Json& o : t.defs->file("visitors").list) if (o["brings"].has(k)) last = std::max<double>(last, t.story["came"][o["key"].str()].num());
		days += std::max(0., at - last - (t.store[size_t(g)] < 1 ? 2 : 6));
	}
	return days;
}
/** Who might come on that day: whoever is wanted most for what they carry, but nobody again and again. */
static const Json* visitorFor(Town& t, double at)
{
	std::vector<const Json*> all;
	double best = -1e9;
	for (const Json& e : t.defs->file("visitors").list)
	{
		const std::string& key = e["key"].str();
		const Json& came = t.story["came"][key];
		if (!meets(t, e["when"], at) || (came.kind != Json::Null && at - came.number < 5)) continue;
		const int n = t.story["visits"][key].whole();
		if (e["sure"].yes() && size_t(n) < e["visits"].size()) return &e;                  // the story needs him before its end
		const double wanted = missed(t, e, at) - 3 * n;
		if (wanted > best) best = wanted, all.clear();
		if (wanted == best) all.push_back(&e);
	}
	return all.empty() ? nullptr : all[size_t(t.dice.below(int(all.size())))];
}
bool storyHinted(const Town& t, int compound)
{
	if (t.craft->hinted(compound, t.bond)) return true;
	for (const Json& j : t.defs->file("scrolls").list) if (t.story["jars"].has(j["id"].str()) && t.craft->compound(j["find"].str()) == compound) return true;
	return false;
}
/** A compound the book shows only as a shadow; another one every day. */
static const Compound* unknown(const Town& t)
{
	for (size_t i = 0; i < t.foundCompounds.size(); ++i)
	{
		const size_t k = (i + size_t(t.day) * 7) % t.foundCompounds.size();
		if (!t.foundCompounds[k] && storyHinted(t, int(k)) && !t.craft->compounds[k].hint.empty()) return &t.craft->compounds[k];
	}
	return nullptr;
}
static const Json* eventFor(Town& t, double at, bool soon = false)
{
	std::vector<const Json*> all;
	for (const Json& e : t.defs->file("letters")["events"].list)
	{
		const std::string& key = e["key"].str();
		const Json& seen = t.story["seen"][key];
		if ((seen.kind != Json::Null && (!e["again"].num() || (!soon && at - seen.number < e["again"].num()))) || !meets(t, e["when"], at) || (e["person"].yes() && !somebody(t, e)) || (e["clue"].yes() && !unknown(t))) continue;
		if (e["sure"].yes()) return &e;                                          // the first snow does not wait its turn
		for (int i = seen.kind == Json::Null ? 3 : 1; i > 0; --i) all.push_back(&e);
	}
	return !all.empty() ? all[size_t(t.dice.below(int(all.size())))] : soon ? nullptr : eventFor(t, at, true);
}
/** Whom an event is about: chosen the evening before, because the letter names them already. */
static Words cast(Town& t, const Json& e)
{
	const Person* p = somebody(t, e);
	if (!p) return {};
	const Person* q = friendOf(t, *p) ? friendOf(t, *p) : somebody(t, Json::object(), p->id);
	return { { "ad", p->name }, { "dost", q ? q->name : t.defs->file("story")["names"]["dumae"].str() } };
}
static void happen(Town& t, const Json& e, Words words)
{
	if (const Compound* c = unknown(t); c && e["clue"].yes()) words.emplace_back("ipucu", c->hint);
	note(t, "seen", e["key"].str());
	const std::string got = bring(t, e);
	post(t, fill(e["title"].str(), words), fill(e["text"].str(), words) + got);
	if (e.has("wish")) if (const Json& w = wishEntry(t, e["wish"].str()); w.size()) ask(t, w, false);
}

// ---- festivals: the last day of every season
static const Json& festivalAt(const Town& t, double at)
{
	static const Json none;
	for (const Json& f : t.defs->file("festivals").list) if (f["season"].whole() == int(at / 5) % 4) return f;
	return none;
}
static void festival(Town& t, int hour)
{
	const int d = int(t.day + 1e-6), inSeason = d % 5;
	const Json& f = festivalAt(t, t.day);
	if (hour == 7 && inSeason >= 1 && inSeason <= 3)
	{
		const Json& w = f["wishes"][size_t(d / 20 % 2 * 3 + inSeason - 1)];         // every other year the same three
		if (inSeason == 1) post(t, f["name"].str(), turn(t, f["key"].str() + ".herald", f["herald"])), t.story.set("ready", 0);
		if (w.size() && (d >= 5 || inSeason == 2)) ask(t, w, false);         // in the very first spring only one thing is asked
	}
	if (hour == 10 && inSeason == 4)
	{
		t.festival = f["key"].str();
		t.notices.push_back({ Notice::Festival, f["name"].str(), turn(t, f["key"].str() + ".begin", f["begin"]) });
		today(t, "festival", f["name"].str());
	}
	if (hour == 22 && !t.festival.empty() && t.festival == f["key"].str())
	{
		const int ready = std::clamp(t.story["ready"].whole(), 0, 3);
		const std::string got = bring(t, f, 1 + ready * .5f);
		post(t, f["name"].str(), f["end"][size_t(ready)].str() + got);
		t.festival.clear();
		t.wishes.erase(std::remove_if(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return entry(f["wishes"], w.key).size() || !w.festival.empty(); }), t.wishes.end());
	}
}

// ---- the evening letter
/** Two sentences about the day, and what tomorrow brings; that is remembered and will be so. */
static void evening(Town& t)
{
	const Json& all = t.defs->file("letters")["evening"];
	const double morning = std::floor(t.day + 1e-6) + 1 + 7 / 24.;
	// Tomorrow is settled first: the one it speaks of does not write.
	Json next = Json::object();
	std::string hook;
	const auto promise = [&](const char* kind, const Json& e, const std::string& line)
	{
		const Words who = e["person"].yes() ? cast(t, e) : Words{};
		next.set("kind", kind).set("key", e["key"].str());
		for (const auto& [k, v] : who) next.set(k, v);
		hook = fill(line, who);
	};
	const double at9 = morning + 2 / 24.;
	const Json& tozan = entry(t.defs->file("visitors"), "tozan");
	const Json* event = eventFor(t, at9);
	const Json* guest = visitorFor(t, morning);
	double came = 0;
	for (const auto& [k, v] : t.story["came"].fields) came = std::max(came, v.number);
	// The sweep comes when all four have told what they did in all those years.
	const bool four = std::all_of(FolkIds, FolkIds + 4, [&](const char* f) { return t.story["seen"].has(std::string("sir_") + f); });
	if (four && !t.story["called"].yes()) promise("sweep", tozan, tozan["last_hook"].str());
	else if (int(morning) % 5 == 4) promise("festival", festivalAt(t, morning), turn(t, festivalAt(t, morning)["key"].str() + ".hook", festivalAt(t, morning)["hook"]));
	else if (event && (*event)["sure"].yes() && !(guest && t.day - came > 4)) promise("event", *event, (*event)["hook"].str());
	else
	{
		std::vector<const Json*> elders;
		for (const char* who : Elders) if (const Json& e = nextOf(t, who, morning); e.has("hook")) elders.push_back(&e);
		if (guest && t.day - came >= 1.5) { const Json& v = (*guest)["visits"][size_t(t.story["visits"][(*guest)["key"].str()].whole())]; promise("visitor", *guest, v.has("hook") ? v["hook"].str() : anyOf(t.dice, (*guest)["hook"])); }
		else if (!elders.empty() && t.wishes.size() < 4 && t.dice.unit() < .5f) { const Json& e = *elders[size_t(t.dice.below(int(elders.size())))]; promise("wish", e, e["hook"].str()); }
		else if (event) promise("event", *event, (*event)["hook"].str());
		else if (guest) promise("visitor", *guest, anyOf(t.dice, (*guest)["hook"]));
	}

	// Today.
	int by = int(t.day) % 4;
	for (int i = 0; i < 4 && hook.find(t.defs->file("story")["names"][Elders[by]].str()) != std::string::npos; ++i) by = (by + 1) % 4;
	const Json& voice = all[Elders[by]], day = t.story["today"];
	Words words;
	const auto word = [&](const char* k, const std::string& v) { for (auto& [key, old] : words) if (key == k) { old = v; return; } words.emplace_back(k, v); };
	std::vector<const char*> facts;
	const std::string& writer = t.defs->file("story")["names"][Elders[by]].str();
	const auto fact = [&](const char* what, const char* as)
	{
		std::string last;
		for (const Json& j : day[what].list) if (j.str() != writer) last = j.str();                 // nobody writes about himself as of another
		if (last.starts_with("The ")) last[0] = 't';
		if (!last.empty()) facts.push_back(as), word(as, last);
	};
	fact("source", "kaynak"); fact("festival", "senlik"); fact("joined", "gelen"); fact("found", "bilesik"); fact("made", "esya"); fact("wish", "istek"); fact("built", "yapi"); fact("visitor", "konuk");
	word("n", inWords(day["joined"].size()));
	if (day["joined"].size() > 1) std::replace_if(facts.begin(), facts.end(), [](const char* f) { return std::string_view(f) == "gelen"; }, "gelenler");
	// The great things always, then one of the others, then the weather or how people feel.
	std::string text;
	int said = 0;
	const auto say = [&](const char* what) { const std::string s = turn(t, std::string(Elders[by]) + "." + what, voice[what]); if (s.empty()) return; text += (said ? " " : "") + fill(s, words); ++said; };
	if (!facts.empty()) { const size_t first = std::string_view(facts[0]) == "kaynak" || std::string_view(facts[0]) == "senlik" ? 0 : size_t(t.dice.below(int(facts.size()))); say(facts[first]); facts.erase(facts.begin() + long(first)); }
	if (!facts.empty() && t.dice.unit() < .7f) say(facts[size_t(t.dice.below(int(facts.size())))]);
	const Sky sky = t.skyAt(std::floor(t.day + 1e-6) + .5);
	const char* const weather = sky == Sky::Yagis ? t.season() == 3 ? "kar" : "yagmur" : sky == Sky::Sis ? "sis" : sky == Sky::Bulut ? "bulut" : "gunes";
	if (said == 0) say("sakin");
	if (said == 1) say(t.dice.unit() < .5f ? weather : t.calm() > 70 ? "neseli" : t.calm() > 45 ? "iyi" : "durgun");

	t.story.set("next", next).set("today", Json::object());
	post(t, fill(all["title"].str(), { { "ad", writer } }), hook.empty() ? text : text + "\n\n" + hook);
}

// ---- calling: the elders teach it, one at a time
static const Json& lessonOf(const Town& t, int calling) { return t.defs->file("lessons")["lessons"][t.defs->callings[size_t(calling)].id]; }
static int elderOf(const Town& t, int folk) { for (const Person& p : t.people) if (folk >= 0 && folk < 4 && p.elder == Elders[folk]) return p.id; return -1; }
static void stage(Town& t, int now, int calling = -1) { Json j = Json::object(); if (now) j.set("stage", now).set("since", t.day).set("calling", calling < 0 ? std::string() : t.defs->callings[size_t(calling)].id); t.story.set("teaching", j); }
Lesson storyLesson(const Town& t)
{
	const Json& j = t.story["teaching"];
	Lesson l{ callingOf(t, j["calling"].str()), j["stage"].whole(), -1 };
	if (l.stage < 4 && (l.calling < 0 || t.callings.size() != t.defs->callings.size())) return {};
	if (l.calling >= 0) l.person = elderOf(t, int(t.defs->callings[size_t(l.calling)].folk));
	return l;
}
static std::pair<float, float> atHearth(const Town& t) { const Building* b = standing(t, t.defs->building("ocak")); return b ? std::pair<float, float>{ b->x + Town::width(t.def(*b), b->turn) / 2.f, b->y + Town::depth(t.def(*b), b->turn) / 2.f } : std::pair<float, float>{ -1.f, -1.f }; }
/** The next calling that is due: always the first ones of all four before the second ones. -1: none. */
static int nextLesson(const Town& t)
{
	if (t.callings.size() != t.defs->callings.size() || atHearth(t).first < 0) return -1;
	const bool first = std::none_of(t.callings.begin(), t.callings.end(), [](const Known& k) { return k.known; });
	if (first && !t.story["steps"].has("el") && t.day < 2.5) return -1;
	int best = -1;
	for (size_t i = 0; i < t.callings.size(); ++i)
	{
		const CallingDef& c = t.defs->callings[i];
		const float bond = t.bond[size_t(c.folk)];
		if (t.callings[i].known || elderOf(t, int(c.folk)) < 0) continue;
		// The very first one does something in every town, whatever stands there: warmth or water, from whoever is closer.
		if (first ? c.bond > 12 || (c.folk != Folk::Kor && c.folk != Folk::Akar) : bond < c.bond) continue;
		if (best < 0 || c.bond < t.defs->callings[size_t(best)].bond || (c.bond == t.defs->callings[size_t(best)].bond && bond > t.bond[size_t(t.defs->callings[size_t(best)].folk)])) best = int(i);
	}
	return best;
}
/** Once an hour: whether it is time for a letter, and nobody waits at the hearth for ever. */
static void teaching(Town& t, int hour)
{
	const auto open = [](const std::vector<uint8_t>& v) { return int(std::count(v.begin(), v.end(), uint8_t(1))); };
	if (const int n = open(t.openBuildings) + open(t.openBlueprints) + open(t.openTechniques); n != t.story["opened"]["n"].whole(-1)) t.story.set("opened", Json::object().set("n", n).set("day", t.day));
	const Lesson l = storyLesson(t);
	const double since = t.day - t.story["teaching"]["since"].num();
	if (l.stage == 1 && since > .3) return storyCome(t);
	if (l.stage == 2 && since > .12) return storyTeach(t, l.calling);          // the elder was held up; it counts all the same
	if (l.stage == 3 && since > 1.2) return stage(t, 0);
	if (l.stage || t.story["night"].whole() == 1 || int(t.day + 1e-6) % 5 == 4) return;
	// One new thing at a time: some days after the last one, and never together with a building or a blueprint.
	const int next = nextLesson(t);
	if (next < 0) return;
	const Json& e = lessonOf(t, next);
	const int from = e["hour"].whole(8);
	double last = -9;
	for (const auto& [k, day] : t.story["taught"].fields) last = std::max(last, day.number);
	if (hour < from || hour > std::max(17, from) || t.day - last < 1.6 || t.day - t.story["opened"]["day"].num() < .2) return;
	post(t, e["title"].str(), e["letter"].str());
	stage(t, 1, next);
}
void storyCome(Town& t)
{
	const Lesson l = storyLesson(t);
	if (l.stage == 1) { stage(t, 2, l.calling); callingShow(t, l.person, l.calling); }
	if (l.stage != 4) return;
	stage(t, 5);
	for (int f = 0; f < 4; ++f)
		for (size_t i = 0; i < t.defs->callings.size(); ++i) if (int(t.defs->callings[i].folk) == f && elderOf(t, f) >= 0) { callingShow(t, elderOf(t, f), int(i)); break; }
}
static bool learn(Town& t, int calling)
{
	if (size_t(calling) >= t.callings.size() || t.callings[size_t(calling)].known) return false;
	t.callings[size_t(calling)] = { true, t.day };
	note(t, "taught", t.defs->callings[size_t(calling)].id);
	if (const Lesson l = storyLesson(t); l.stage != 1 && l.stage != 2) stage(t, 3, calling);
	else if (l.calling == calling) stage(t, 3, calling);                      // another elder waits at the hearth: one thing at a time
	return true;
}
void storyTeach(Town& t, int calling)
{
	if (!learn(t, calling)) return;
	const CallingDef& c = t.defs->callings[size_t(calling)];
	const auto [x, y] = atHearth(t);
	t.notices.push_back({ Notice::Called, c.name, lessonOf(t, calling)["show"].str(), -1, elderOf(t, int(c.folk)), x, y });
}
/** The kettle: how the Night ends. */
static void tea(Town& t, const char* how)
{
	const Json& night = t.defs->file("lessons")["night"];
	const auto [x, y] = atHearth(t);
	stage(t, 0);
	cheer(t, 10);
	t.notices.push_back({ Notice::Called, night["name"].str(), night[how].str(), -1, -1, x, y });
}
std::string storyReady(Town& t)
{
	if (storyLesson(t).stage != 5) return "There's no kettle on.";
	const Json& early = t.defs->file("lessons")["night"]["early"];
	if (t.day - t.story["teaching"]["since"].num() < .03) return turn(t, "early", early);
	tea(t, "ready");
	return {};
}
static bool nearHome(const Town& t, const Wish& w, const std::vector<Spot>& way)
{
	const Building* b = homeOf(t, w.person);
	return b && std::any_of(way.begin(), way.end(), [&](const Spot& s) { return std::hypot(s.x - float(b->x) - 1.5f, s.y - float(b->y) - 1.5f) <= Near; });
}
std::vector<Spot> storyCalls(const Town& t, int calling)
{
	std::vector<Spot> all;
	for (const Wish& w : t.wishes) if (w.calling == calling && calling >= 0) if (const Building* b = homeOf(t, w.person)) all.push_back({ b->x + 1.5f, b->y + 1.5f });
	return all;
}
/** The Keeper has called: the first time is thanked for, whoever wished for it is content, and what two breaths made is told once. */
static void heard(Town& t, int id)
{
	const auto at = std::find_if(t.called.begin(), t.called.end(), [&](const Called& c) { return c.id == id; });
	if (at == t.called.end()) return;
	const Called c = *at;
	const float x = c.way.empty() ? -1 : c.way.back().x, y = c.way.empty() ? -1 : c.way.back().y;
	if (const std::string u = UnionIds[int(c.unity)]; c.unity != Union::None && !t.story["met"].has(u))
	{
		note(t, "met", u);
		t.notices.push_back({ Notice::Discovery, t.defs->file("story")["unions"][u]["title"].str(), t.defs->file("lessons")["meets"][u]["text"].str(), -1, -1, x, y });
	}
	if (c.person >= 0 || c.calling < 0) return;
	const std::string& name = t.defs->callings[size_t(c.calling)].id;
	if (!t.story["used"].has(name))
	{
		note(t, "used", name);
		const Json& e = lessonOf(t, c.calling);
		const std::string got = bring(t, e);
		t.notices.push_back({ Notice::Say, e["title"].str(), e["thanks"].str() + got, -1, elderOf(t, int(c.folk)) });
	}
	if (const Lesson l = storyLesson(t); l.stage == 3 && l.calling == c.calling) stage(t, 0);
	for (Wish& w : t.wishes) if (w.calling == c.calling && nearHome(t, w, c.way)) { w.calling = -1; storyFulfil(t, w.id, -1); return; }
}
static void metOld(Town& t, int folk)
{
	const Json& e = t.defs->file("lessons")["old"][FolkIds[folk]];
	Notice n{ Notice::OldOne, e["name"].str(), e["text"].str() };
	for (const OldOne& o : t.old) if (int(o.folk) == folk) n.x = o.x, n.y = o.y;
	note(t, "old", FolkIds[folk]);
	t.notices.push_back(n);
}
/** A jar of the old Keeper (data/scrolls.json, one for each calling that reaches it). The front of the notes is read in the order they are found, on the back stands how to make something; some teach another calling before its time. */
static void jar(Town& t, int id)
{
	const auto at = std::find_if(t.scrolls.begin(), t.scrolls.end(), [&](const Scroll& s) { return s.id == id; });
	if (at == t.scrolls.end() || at->calling < 0) return;
	const Json *e = nullptr, &say = t.defs->file("lessons")["note"];
	for (const Json& j : t.defs->file("scrolls").list) if (j["calling"].str() == t.defs->callings[size_t(at->calling)].id) e = &j;
	if (!e || t.story["jars"].has((*e)["id"].str())) return;
	const size_t before = t.story["jars"].size();
	note(t, "jars", (*e)["id"].str());
	std::string text = "“" + say["texts"][before].str() + "”\n\n" + fill(say["back"].str(), { { "ipucu", (*e)["text"].str() } });
	if (const int early = callingOf(t, (*e)["teaches"].str()); early >= 0 && learn(t, early)) text += "\n\n" + fill(say["gift"].str(), { { "cagri", t.defs->callings[size_t(early)].name } });
	t.letters.push_back({ int(t.day), say["title"].str(), text });
	t.notices.push_back({ Notice::Scroll, say["title"].str(), (*e)["where"].str(), -1, -1, at->x, at->y });
}

void storyStart(Town& t)
{
	const Json& first = t.defs->file("story")["first"];
	t.story = Json::object();
	const std::string got = bring(t, first);
	post(t, first["title"].str(), first["text"].str() + got);
	lookAround(t);
	topUp(t, 2);
}
void storyHour(Town& t, int hour)
{
	if (t.visitor.here && t.day + 1e-6 >= t.visitor.leaves) t.visitor.here = false;
	festival(t, hour);
	const Json next = t.story["next"];
	const std::string& kind = next["kind"].str(), &key = next["key"].str();
	if (hour == 7 && (kind == "visitor" || kind == "sweep")) visit(t, entry(t.defs->file("visitors"), key), kind == "sweep");
	if (hour == 7 && kind == "sweep") t.story.set("called", true);
	if (hour == 7 && kind == "wish") if (const Json& e = wishEntry(t, key); t.wishes.size() < MostWishes) ask(t, e, true);
	if (hour == 9 && kind == "event") happen(t, entry(t.defs->file("letters")["events"], key), { { "ad", next["ad"].str() }, { "dost", next["dost"].str() } });
	if (hour >= 9 && t.story["called"].yes() && !t.story["done"].has("gece") && std::none_of(t.wishes.begin(), t.wishes.end(), [](const Wish& w) { return w.key == "gece"; }))
	{
		if (const auto o = std::find_if(t.wishes.begin(), t.wishes.end(), [](const Wish& w) { return !w.story; }); t.wishes.size() >= MostWishes && o != t.wishes.end()) t.wishes.erase(o);
		ask(t, wishEntry(t, "gece"), true);
	}
	if (hour == 20 && t.story["night"].whole() == 1)
	{
		// The Night of the Four Breaths; the letter of chapter six is the letter of this evening.
		t.story.set("night", 2).set("next", Json::object());
		t.festival = "dort_nefes";
		t.notices.push_back({ Notice::Festival, "The Night of Four Breaths", "The hearth is lit." });
		stage(t, 4);
	}
	else if (hour == 20) evening(t);
	if (hour == 3 && t.festival == "dort_nefes") { t.festival.clear(); if (storyLesson(t).stage >= 4) tea(t, "itself"); }
	lookAround(t);
	if (((hour >= 7 && hour < 21) || t.wishes.empty()) && !(storyLesson(t).stage && !t.wishes.empty() && t.day - t.story["teaching"]["since"].num() < .4)) topUp(t, hour == 7 || hour == 13 ? 3 : 2);      // while an elder teaches nobody else wants anything
	teaching(t, hour);
}
void storyWhistle(Town& t)
{
	const Json next = t.story["next"], &all = t.defs->file("visitors");
	const bool sweep = next["kind"].str() == "sweep", promised = sweep || next["kind"].str() == "visitor";
	const Json* who = promised ? &entry(all, next["key"].str()) : visitorFor(t, t.day);
	double last = 1e9;
	if (!who) for (const Json& e : all.list) if (const Json& came = t.story["came"][e["key"].str()]; came.kind != Json::Null && came.number < last) last = came.number, who = &e;
	if (!who || t.visitor.here) return;
	visit(t, *who, sweep);
	if (sweep) t.story.set("called", true);
	if (promised) t.story.set("next", Json::object());
	if (t.hour() > 15) t.visitor.leaves += 1;                              // who comes in the evening stays the night
}
void storyEvent(Town& t, const char* what, int id)
{
	const std::string_view w = what;
	if (w == "built") { if (const Building* b = t.building(id); b && t.def(*b).kind != "sus") today(t, "built", t.def(*b).name); }
	else if (w == "made") { if (const Item* i = t.item(id)) today(t, "made", i->name); }
	else if (w == "joined") { if (const Person* p = t.person(id)) today(t, "joined", p->name); }
	else if (w == "compound") today(t, "found", t.craft->compounds[size_t(id)].name);
	else if (w == "called") heard(t, id);
	else if (w == "taught") { if (const Lesson l = storyLesson(t); l.stage && l.stage < 3 && l.calling == id) storyTeach(t, id); }
	else if (w == "old") { if (id >= 0 && id < 4 && !t.story["old"].has(FolkIds[id])) metOld(t, id); }
	else if (w == "scroll") jar(t, id);
	lookAround(t);
}

Advice storyAdvice(const Town& t)
{
	if (!t.winter || t.people.empty() || t.word.coldTold) return {};          // while somebody freezes there is one thing to do, and the notice has said it
	const double of = std::fmod(t.day, 20.);                                 // the day of the year
	const Reckoning& r = t.reckoning;
	const Customs& so = t.decided.empty() ? t.customs : t.decided.back().to;  // what has been ordered counts, also when it only holds from tonight
	int sites = 0, beds = 0, grown = 0;
	for (const Building& b : t.buildings) sites += !b.done, beds += t.def(b).kind == "ev" ? t.def(b).beds : 0;
	for (const Person& p : t.people) grown += p.stage == Stage::Grown || p.stage == Stage::Young;
	// In the frost a wood far out costs more than it brings: whoever fells there freezes, and what they fell stays there.
	const auto farOut = [&](const Yard& y)
	{
		constexpr float Far = 30;
		float n = 0;
		for (int i : y.tiles) n += std::hypot(float(i % MapSize - t.land.hearthX), float(i / MapSize - t.land.hearthY));
		return of >= 15 && y.kind == YardKind::Wood && n > Far * float(y.tiles.size());
	};
	const auto fells = [&](const Yard& y) { return standing(t, y) > 0 && !farOut(y); };
	const auto tens = [](float n) { return int(std::ceil(n / 10)) * 10; };
	for (const Json& e : t.defs->file("story")["winter"].list)
	{
		if ((e.has("from") && of < e["from"].num()) || (e.has("to") && of >= e["to"].num()) || (e.has("sites") && sites >= e["sites"].whole())) continue;
		Advice a{ e["key"].str(), {}, e["open"].str() };
		const char* text = "text";
		if (const std::string& w = e["short"].str(); !w.empty())
		{
			// "winter": the wood up to the thaw, also while the next harvest comes before the cold.
			const float days = w == "food" ? r.foodDays : e.has("share") ? r.fuelAll : r.fuelNights;      // more hands in the woods bring none of it nearer
			if ((w == "food" ? r.food : r.fuel).empty() || (a.n = (w == "winter" ? r.sees : r.until) - int(days)) < e["by"].whole(1)) continue;
		}
		std::string trees, lasts, ripe, house;
		const auto days = [](int n) { return tr(n == 1 ? "{0} day" : "{0} days", inWords(size_t(n))); };
		const Yard* yard = nullptr;
		if (e.has("build"))
		{
			const int def = t.defs->building(e["build"].str());
			if (std::any_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.def == def; })) continue;
		}
		else if (e.has("beds")) { if ((a.n = int(t.people.size()) - beds) <= 0) continue; }
		else if (e.has("yard"))
		{
			float has = 0;
			for (const Yard& y : t.yards) if (y.kind == YardKind::Field) text = "more", has += float(y.tiles.size());
			if ((a.n = tens(e["each"].num() * float(t.people.size()) - has)) <= 0) continue;
		}
		else if (e.has("trees"))
		{
			// The first one in any case, another when nearly all of it is down and the wood does not last anyway; in the frost it sends nobody out to a new one.
			int stand = 0;
			for (const Yard& y : t.yards) if (y.kind == YardKind::Wood) text = "more", stand += standing(t, y);
			a.n = tens(e["trees"].num() * float(t.people.size()));
			if (*text == 'm' && ((e.has("frost") && of >= e["frost"].num()) || stand > a.n / 6 || r.fuel.empty() || r.fuelAll >= float(r.sees))) continue;
			// Nothing was felled there: it has always been too small.
			if (*text == 'm' && std::none_of(t.felled.begin(), t.felled.end(), [&](const Felled& f) { const Plant& q = t.land.plants[size_t(f.plant)]; const Yard* y = t.yard(t.yardOf[Land::at(int(q.x), int(q.y))]); return y && y->kind == YardKind::Wood; }))
				text = "small", trees = tr(stand > 1 ? "{0} trees" : stand ? "{0} tree" : "no trees", inWords(size_t(stand)));
		}
		else if (e.has("home"))
		{
			const auto wood = std::find_if(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.hands && farOut(y); });
			if (wood == t.yards.end()) continue;
			a.place = wood->id;
		}
		else if (e.has("dry"))
		{
			// Only where that helps: water is in reach, and nobody carries it yet.
			const auto field = std::find_if(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.thirst >= 0 && y.hands && y.urgency < 2 && std::any_of(y.tiles.begin(), y.tiles.end(), [&](int i) { return thirsty(t, i); }) && waterFor(t, y) >= 0; });
			if (field == t.yards.end()) continue;
			a.n = field->hands; a.place = field->id;
		}
		else if (e.has("share"))
		{
			a.n = int(e["share"].num() * float(grown));
			const auto wood = std::find_if(t.yards.begin(), t.yards.end(), fells);
			if (a.n < 2 || wood == t.yards.end() || std::any_of(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.hands >= a.n && fells(y); })) continue;
			a.place = wood->id;
		}
		else if (e.has("idle"))
		{
			// The line has asked for this workshop, so it also says that nobody was sent there.
			const auto shop = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && !b.hands && t.def(b).id == e["idle"].str(); });
			if (shop == t.buildings.end()) continue;
			if (const int grain = t.defs->good(e["of"].str()); grain >= 0 && t.store[size_t(grain)] * portions(t, grain) - seedKept(t, grain) < 8) continue;      // nothing to work on
			a.n = e["hands"].whole(); a.place = shop->id;
		}
		else if (e.has("waits"))
		{
			// What houses that are being built lack and nobody has yet, neither lying nor on a back; the heaps beside them are in the store, too.
			const int good = t.defs->good(e["waits"].str());
			float lack = -t.store[size_t(good)];
			int many = 0;
			bool chosen = false;
			const Building* first = nullptr;
			for (const Building& b : t.buildings)
				if (!b.done && b.built < 1) for (const Amount& c : t.def(b).cost) if (c.good == good)
				{
					const float there = lies(t, b.id, good);
					lack += std::max(c.n, there);
					if (there > c.n - .5f) continue;
					++many; chosen = chosen || b.urgency > 1;
					if (!first || (t.def(b).kind == "ev" && t.def(*first).kind != "ev")) first = &b;      // beds before workshops
				}
			for (const Person& p : t.people) if (p.load.good == good) lack -= p.load.n;
			if (!first || lack < e["by"].num()) continue;
			// The pit that has the most of it left where it comes fast, and until when it stays as it is. A tile gives one load a season (Yards.cpp, Grounds), so a pit has as many tiles as loads are missing.
			int pits = 0;
			bool sent = false;
			Find best;
			for (const Yard& y : t.yards) if (y.kind == YardKind::Dig) for (const Find& f : findsOf(t, y)) if (f.good == good)
			{
				if (!pits++ || f.left > best.left) best = f, yard = &y;
				sent = sent || (y.hands > 0 && f.left >= 1);
			}
			const int back = int(best.back - t.day);
			house = t.def(*first).name;
			a.n = std::max(e["tiles"].whole(10), tens(lack));
			if (!pits) {}
			else if (best.left < 1 && pits < 3 && back > 1 && t.season() != 3) text = "another", ripe = days(back);
			else if (!sent && best.left >= 1) text = "hands", a.open = "yard", a.place = yard->id, a.n = 3;
			else if (many > 1 && !chosen) text = "first", a.open = "yard", a.place = first->id, a.n = many;
			else continue;
		}
		else if (e.has("food"))
		{
			// When the store ends before the next harvest: fish first, then what grows wild, then more hands for both when it is nearly empty. A place that gives nothing just now is no answer.
			if (r.food.empty() || int(r.foodDays) >= r.until) continue;
			lasts = r.foodDays < 1 ? tr("less than a day") : days(int(r.foodDays)); ripe = days(r.until);
			const int most = r.foodDays < 3 ? std::max(2, int(e["most"].num() * float(grown))) : 1;
			text = nullptr;
			for (const auto& [kind, name] : { std::pair{ YardKind::Fish, "fish" }, std::pair{ YardKind::Gather, "gather" } })
			{
				if (kind == YardKind::Gather && t.season() == 3) break;
				const auto is = [&](const Yard& y) { return y.kind == kind; };
				const auto calls = std::find_if(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return is(y) && !idleWood(t, y); });
				if (std::none_of(t.yards.begin(), t.yards.end(), is)) text = name, a.open = std::string("insa:yard=") + name;
				else if (calls != t.yards.end() && std::none_of(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return is(y) && y.hands >= most; })) text = "text", a.open = "yard", a.place = calls->id, a.n = std::max(2, most);
				if (text) break;
			}
			if (!text) continue;
		}
		else if (e.has("tighter")) { if ((e["tighter"].str() == "hearths" ? so.hearths : so.ration) >= 2) continue; }
		else if (e.has("looser"))
		{
			// Whoever lives tighter than need be is told that, too; only when there is plenty, or it would be said and taken back from one day to the next.
			const bool fires = e["looser"].str() == "hearths";
			Customs c = so;
			if ((fires ? c.hearths : c.ration)-- <= 0) continue;
			const Reckoning then = t.count(c);
			if ((fires ? then.fuelNights : then.foodDays) < 1.5f * float(r.until) + 2) continue;
		}
		if (a.place >= 0) yard = t.yard(a.place);
		if (a.place >= 0) a.open += ":" + std::to_string(a.place);
		a.text = raised(fill(e[text].str(), { { "n", inWords(size_t(a.n)) }, { "trees", trees }, { "lasts", lasts }, { "ripe", ripe }, { "haus", house }, { "yer", yard ? yard->name : std::string() } }));
		// Whoever builds what the line asks for should not be startled by the bar afterwards.
		if (const int def = a.open.starts_with("insa:put=") ? t.defs->building(a.open.substr(9)) : -1; def >= 0 && r.night > 0)
			for (const Amount& c : t.defs->buildings[size_t(def)].cost)
				if (const int nights = int(c.n / r.night); t.defs->goods[size_t(c.good)].id == "odun" && nights > 2)
					a.cost = fill(t.defs->file("story")["cost"].str(), { { "n", inWords(size_t(c.n)) }, { "nights", inWords(size_t(nights)) } });
		return a;
	}
	return {};
}
std::string storyNow(const Town& t)
{
	if (t.winter) { const Advice a = storyAdvice(t); return a.cost.empty() ? a.text : a.text + " " + a.cost; }
	const Json& story = t.defs->file("story");
	if (const Lesson l = storyLesson(t); l.stage)
	{
		const Json& now = t.defs->file("lessons")["now"];
		if (l.stage >= 4) return now["tea"].str();
		if (l.stage < 3) return fill(now["wait"].str(), { { "ad", t.person(l.person) ? t.person(l.person)->name : std::string() } });
		return fill(t.defs->file("lessons")["lessons"][t.defs->callings[size_t(l.calling)].id]["try"].str(), { { "cagri", t.defs->callings[size_t(l.calling)].name } });
	}
	const auto ready = [&](double days) { for (const Wish& w : t.wishes) if (t.day - w.born < days && storyCan(t, w)) return fill(story["now"]["wish"].str(), { { "istek", w.title } }); return std::string(); };
	if (const std::string s = ready(2); !s.empty()) return s;                    // somebody waits; one that is left lying does not hold up the lessons
	if (!t.festival.empty()) return story["now"]["festival"].str();
	for (const Json& s : story["steps"].list) if (!t.story["steps"].has(s["key"].str()) && since(t, "first", s["key"].str()) >= 0 && since(t, "first", s["key"].str()) < 2) return s["text"].str();
	if (const std::string s = ready(1e9); !s.empty()) return s;
	if (t.visitor.here) return fill(story["now"]["visitor"].str(), { { "ad", t.visitor.name } });
	if (const Compound* c = unknown(t)) return fill(story["now"]["clue"].str(), { { "ipucu", c->hint } });
	return {};
}

/** "a, b and c" */
static std::string listed(const std::vector<std::string>& all)
{
	std::string s;
	for (size_t i = 0; i < all.size(); ++i) s = i == 0 ? all[i] : i + 1 < all.size() ? s + ", " + all[i] : tr("{0} and {1}", s, all[i]);
	return s;
}
/** What of these conditions is not so yet, each as one can say it after "after". */
static std::vector<std::string> missing(const Town& t, const Json& e)
{
	std::vector<std::string> all;
	const auto more = [&](int wanted, int has, const char* one, const char* many) { if (const int still = wanted - has; still > 0) all.push_back(tr(has > 0 ? "{0} more {1}" : "{0} {1}", inWords(size_t(still)), still > 1 ? many : one)); };
	for (const auto& [k, v] : e["when"].fields)
	{
		if (k == "built") { for (const Json& j : v.list) if (const int b = t.defs->building(j.str()); !standing(t, b)) all.push_back(tr("the {0}", t.defs->buildings[size_t(b)].name)); }
		else if (k == "homes") more(v.whole(), int(std::count_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.built >= 1 && t.def(b).kind == "ev"; })), "home", "homes");
		else if (k == "items") more(v.whole(), int(t.items.size()), "thing made by your own hand", "things made by your own hand");
		else if (k == "wishes") more(v.whole(), int(t.story["done"].size()), "granted wish", "granted wishes");
		else if (k == "compounds") { if (const int has = int(std::count(t.foundCompounds.begin(), t.foundCompounds.end(), uint8_t(1))); has < v.whole()) all.push_back(tr("{0} finds in your notebook ({1} so far)", v.whole(), has)); }
		else if (k == "bond") { for (int f = 0; f < 4; ++f) if (const float much = v[FolkIds[f]].num(); t.bond[size_t(f)] < much) all.push_back(tr("a bond of {0} with {1}'s folk", int(much), t.defs->file("story")["names"][Elders[f]].str())); }
		else if (k == "done") { for (const auto& [key, days] : v.fields) if (!t.story["done"].has(key)) { const Json& w = wishEntry(t, key); all.push_back(tr("{0}'s wish “{1}”", t.defs->file("story")["names"][w["who"].str()].str(), w["title"].str())); } }
	}
	// What the building costs has to be within reach, too.
	std::vector<std::string> goods;
	if (const int b = t.defs->building(e["build"].str()); b >= 0) for (const Amount& a : t.defs->buildings[size_t(b)].cost) if (!within(t, a)) goods.push_back(matter(t, a.good));
	if (!goods.empty()) all.push_back(tr("a way to get {0}", listed(goods)));
	if (all.size() > 2) all.resize(2), all.back() += tr(", for a start");          // a line and not a list: the rest shows when these are done
	return all;
}
std::string storyWaits(const Town& t, int folk)
{
	if (t.winter) return {};                                                    // no bonds, no chapters
	const Json& story = t.defs->file("story");
	const Json& say = story["waits"];
	if (t.chapter < 2)
	{
		const std::vector<std::string> all = missing(t, story["chapters"][1]);
		return folk >= 0 ? std::string() : all.empty() ? say["morning"].str() : fill(say["secret"].str(), { { "liste", listed(all) } });
	}
	if (folk < 0)
	{
		if (std::all_of(t.source.begin(), t.source.end(), [](bool b) { return b; })) return t.chapter < 6 ? say["night"].str() : std::string();
		for (int f = 0; f < 4; ++f) if (!t.source[size_t(f)] && (folk < 0 || t.bond[size_t(f)] > t.bond[size_t(folk)])) folk = f;
	}
	const std::string& who = Elders[folk];
	Words words{ { "ad", story["names"][who].str() }, { "uyku", bondSource(t, folk)["asleep"].str() } };
	if (t.source[size_t(folk)]) return bondSource(t, folk)["awake"].str();
	for (const Json& e : story["wishes"].list)
	{
		if (e["who"].str() != who || t.story["done"].has(e["key"].str())) continue;
		words.emplace_back("istek", e["title"].str());
		if (std::any_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return w.key == e["key"].str(); })) return fill(say["asked"].str(), words);
		const std::vector<std::string> all = missing(t, e);
		words.emplace_back("liste", listed(all));
		return fill(say[great(t, e) ? all.empty() ? "soon" : "great" : all.empty() ? "small_soon" : "small"].str(), words);
	}
	return {};
}

static std::string idAt(const auto& all, int i) { return i < 0 ? std::string() : all[size_t(i)].id; }
Json storyWrite(const Town& t, const Wish& w)
{
	Json j = Json::object(), goods = Json::object(), traits = Json::array();
	for (const Amount& a : w.goods) goods.set(t.defs->goods[size_t(a.good)].id, a.n);
	for (int i : w.traits) traits.push(t.craft->traits[size_t(i)].id);
	j.set("id", w.id).set("person", w.person).set("other", w.other).set("key", w.key).set("title", w.title).set("text", w.text).set("need", w.need).set("thanks", w.thanks).set("story", w.story).set("bond", w.bond).set("born", w.born);
	j.set("goods", goods).set("blueprint", idAt(t.craft->blueprints, w.blueprint)).set("quality", w.quality).set("traits", traits).set("compound", idAt(t.craft->compounds, w.compound));
	j.set("building", idAt(t.defs->buildings, w.building)).set("buildings", w.buildings).set("kind", w.kind).set("near", w.near).set("unity", UnionIds[int(w.unity)]).set("path", w.path).set("festival", w.festival).set("calling", idAt(t.defs->callings, w.calling));
	return j;
}
Wish storyRead(const Town& t, const Json& j)
{
	Wish w;
	w.id = j["id"].whole(); w.person = j["person"].whole(-1); w.other = j["other"].whole(-1); w.key = j["key"].str(); w.title = j["title"].str(); w.text = j["text"].str(); w.need = j["need"].str(); w.thanks = j["thanks"].str(); w.story = j["story"].yes(); w.bond = j["bond"].num(5); w.born = j["born"].number;
	for (const auto& [k, v] : j["goods"].fields) if (const int g = t.defs->good(k); g >= 0) w.goods.push_back({ g, v.num() });
	for (const Json& k : j["traits"].list) if (const int i = t.craft->trait(k.str()); i >= 0) w.traits.push_back(i);
	w.blueprint = t.craft->blueprint(j["blueprint"].str()); w.quality = j["quality"].num(); w.compound = t.craft->compound(j["compound"].str());
	w.building = t.defs->building(j["building"].str()); w.buildings = j["buildings"].whole(); w.kind = j["kind"].str(); w.near = j["near"].num(); w.path = j["path"].yes(); w.festival = j["festival"].str(); w.calling = callingOf(t, j["calling"].str());
	for (int i = 1; i < 8; ++i) if (j["unity"].str() == UnionIds[i]) w.unity = Union(i);
	return w;
}
}
