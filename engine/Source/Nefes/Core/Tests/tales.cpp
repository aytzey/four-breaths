#ifdef NEFES_TESTS
#include "Test.h"
#include "../Story.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
using namespace nefes;

static size_t letters(const std::string& s) { size_t n = 0; for (char c : s) n += (c & 0xC0) != 0x80; return n; }
static void wrong(const std::string& where, const std::string& what) { std::printf("%s: %s\n", where.c_str(), what.c_str()); ++Wrong; }

static bool makeable(const Defs& d, const Craft& c, const Json& e);

/** Every id, every condition, every placeholder; no sentence too long for a card. */
struct Reader
{
	const Defs& d;
	const Craft& c;
	std::set<std::string> wishes, seen, visitors, steps, lessons;

	void text(const std::string& where, const Json& j)
	{
		if (j.kind != Json::String) { if (!j.size()) wrong(where, "no words"); for (const Json& k : j.list) text(where, k); return; }
		const std::string& s = j.str();
		if (s.empty()) wrong(where, "no words");
		size_t from = 0;
		for (size_t i = 0; i < s.size(); ++i)
			if (i + 1 == s.size() || ((s[i] == '.' || s[i] == '?' || s[i] == '!') && s[i + 1] == ' ') || s[i] == '\n') { if (letters(s.substr(from, i - from + 1)) > 160) wrong(where, "a long sentence: " + s.substr(from, i - from + 1)); from = i + 1; }
		if (s.find("  ") != std::string::npos || s.find(" .") != std::string::npos || s.find(" ,") != std::string::npos || s.find('"') != std::string::npos) wrong(where, "untidy: " + s);
		for (size_t i = 0; i < s.size(); ++i) if (s[i] & 0x80) { if (const std::string sign = s.substr(i, 3); sign == "“" || sign == "”" || sign == "…") i += 2; else { wrong(where, "not English: " + s); break; } }
		static const std::set<std::string> names{ "ad", "dost", "mal", "esya", "sifat", "bilesik", "ipucu", "istek", "kaynak", "senlik", "gelen", "n", "yapi", "konuk", "liste", "uyku", "cagri" };
		for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1))
		{
			const std::string name = s.substr(i + 1, s.find('}', i) - i - 1);
			if (!names.count(name)) wrong(where, "no such word: " + name);
		}
	}
	void goods(const std::string& where, const Json& j) { for (const auto& [k, v] : j.fields) if (d.good(k) < 0 || v.num() <= 0) wrong(where, "no such good: " + k); }
	void built(const std::string& where, const std::string& id) { if (d.building(id) < 0) wrong(where, "no such building: " + id); }
	void when(const std::string& where, const Json& w)
	{
		static const std::set<std::string> plain{ "homes", "works", "decor", "path", "people", "fewer", "items", "shown", "pattern", "union", "wishes", "compounds", "chapter", "before", "day", "season", "late", "called" };
		for (const auto& [k, v] : w.fields)
			if (k == "built") { if (v.kind == Json::String) built(where, v.str()); for (const Json& j : v.list) built(where, j.str()); }
			else if (k == "done" || k == "seen") { for (const auto& [key, days] : v.fields) if (!(k == "done" ? wishes : seen).count(key)) wrong(where, "waits for " + key); }
			else if (k == "visits") { if (v.kind == Json::String && !visitors.count(v.str())) wrong(where, "waits for " + v.str()); }
			else if (k == "knows") { if (!lessons.count(v.str())) wrong(where, "waits for " + v.str()); }
			else if (k == "steps") { if (!steps.count(v.str())) wrong(where, "waits for " + v.str()); }
			else if (k == "bond") { for (const auto& [f, n] : v.fields) if (std::find(FolkIds, FolkIds + 4, f) == FolkIds + 4) wrong(where, "no such folk: " + f); }
			else if (k == "source") { if (std::find(FolkIds, FolkIds + 4, v.str()) == FolkIds + 4) wrong(where, "no such folk: " + v.str()); }
			else if (k == "sky") { if (v.str() != "yagis" && v.str() != "sis") wrong(where, "no such sky"); }
			else if (!plain.count(k)) wrong(where, "no such condition: " + k);
	}
	void wish(const Json& e)
	{
		const std::string& where = e["key"].str();
		for (const char* k : { "title", "text", "thanks" }) text(where, e[k]);
		if (letters(e["title"].str()) > 32) wrong(where, "a long title");
		if (e.has("hook")) text(where, e["hook"]);
		goods(where, e["goods"]); when(where, e["when"]); goods(where, e["gives"]);
		if (e.has("make") && c.blueprint(e["make"].str()) < 0) wrong(where, "no such blueprint: " + e["make"].str());
		if (e.has("compound") && c.compound(e["compound"].str()) < 0) wrong(where, "no such compound: " + e["compound"].str());
		for (const Json& j : e["traits"].list) if (c.trait(j.str()) < 0) wrong(where, "no such trait: " + j.str());
		if (e.has("quality") && (e["quality"].whole() < 1 || e["quality"].whole() > 3)) wrong(where, "no such grade");
		if (e.has("nature"))
		{
			bool known = false;
			for (const auto& [folk, all] : d.file("names")["natures"].fields) for (const Json& n : all.list) known = known || (n.str() == e["nature"].str() && (!e.has("folk") || folk == e["folk"].str()));
			if (!known) wrong(where, "nobody is of this nature: " + e["nature"].str());
		}
		if (e.has("build")) built(where, e["build"].str());
		if (e.has("union") && std::find(UnionIds, UnionIds + 8, e["union"].str()) == UnionIds + 8) wrong(where, "no such union");
		for (const Json& j : e["pick"]["good"].list) if (d.good(j.str()) < 0) wrong(where, "no such good: " + j.str());
		for (const Json& j : e["pick"]["item"].list) if (c.blueprint(j.str()) < 0) wrong(where, "no such blueprint: " + j.str());
		const auto call = [&](const std::string& id) { if (!lessons.count(id)) wrong(where, "no such calling: " + id); };
		if (e.has("call")) { call(e["call"].str()); if (e["when"]["knows"].str() != e["call"].str()) wrong(where, "asks for a calling that may be unknown"); }
		for (const Json& j : e["pick"]["call"].list) call(j.str());
		int asks = 0;
		for (const char* k : { "goods", "make", "traits", "compound", "build", "kind", "union", "path", "festival", "pick", "call" }) asks += e.has(k);
		if (!asks) wrong(where, "asks for nothing");
		if ((e.has("make") || e.has("traits") || e.has("compound")) && !makeable(d, c, e)) wrong(where, "nobody can make this");
	}
	void all()
	{
		const Json &story = d.file("story"), &letter = d.file("letters");
		const auto key = [&](std::set<std::string>& to, const Json& e) { if (!to.insert(e["key"].str()).second || e["key"].str().empty()) wrong(e["key"].str(), "a key twice or none"); };
		for (const Json& e : story["wishes"].list) key(wishes, e);
		for (const Json& e : d.file("wishes").list) key(wishes, e);
		for (const Json& f : d.file("festivals").list) for (const Json& e : f["wishes"].list) key(wishes, e);
		for (const Json& e : letter["events"].list) key(seen, e);
		for (const Json& e : d.file("visitors").list) key(visitors, e);
		for (const Json& e : story["steps"].list) key(steps, e);

		// Calling: twelve lessons, what two breaths make, the old neighbors and the jars.
		const Json& call = d.file("lessons");
		for (const CallingDef& k : d.callings)
		{
			lessons.insert(k.id);
			const Json& e = call["lessons"][k.id];
			for (const char* w : { "title", "letter", "show", "try", "thanks" }) text(k.id, e[w]);
			if (e["try"].str().find("{cagri}") == std::string::npos || letters(e["try"].str()) > 100) wrong(k.id, "the advice is too long or does not name it");
			if (letters(e["show"].str()) > 100) wrong(k.id, "too much is said while it is shown");
			goods(k.id, e["gives"]);
		}
		WANT(lessons.size() == 12 && call["lessons"].size() == 12);
		for (const char* part : { "now", "night", "words", "note" }) for (const auto& [k, v] : call[part].fields) if (v.kind == Json::Object) for (const auto& [f, w] : v.fields) text(k, w); else text(k, v);
		WANT(d.file("scrolls").size() == 12 && call["note"]["texts"].size() == 12);
		for (const Json& e : d.file("scrolls").list) { const std::string& k = e["id"].str(); text(k, e["where"]); text(k, e["text"]); if (c.compound(e["find"].str()) < 0) wrong(k, "no such compound"); if (!lessons.count(e["calling"].str()) || (e.has("teaches") && !lessons.count(e["teaches"].str()))) wrong(k, "no such calling"); }
		for (int u = 1; u < 8; ++u) for (const char* k : { "riddle", "text" }) text(UnionIds[u], call["meets"][UnionIds[u]][k]);
		for (int f = 0; f < 4; ++f) for (const char* k : { "name", "shadow", "text" }) text("old neighbor", call["old"][FolkIds[f]][k]);

		std::map<std::string, int> chain;
		for (const Json& e : story["wishes"].list) { wish(e); ++chain[e["who"].str()]; if (!e.has("hook") && e["key"].str().find("_1") == std::string::npos && !e["night"].yes()) wrong(e["key"].str(), "promises nothing"); }
		for (const auto& [k, v] : story["words"]["many"].fields) { text(k, v); if (d.good(k) < 0) wrong(k, "no such good"); }
		for (const auto& [k, v] : story["words"]["one"].fields) { text(k, v); if (c.blueprint(k) < 0) wrong(k, "no such blueprint"); }
		WANT(chain["orukan"] == 8); WANT(chain["nuvali"] == 8); WANT(chain["dumae"] == 9); WANT(chain["pemso"] == 8);
		int once = 0;
		for (const Json& e : d.file("wishes").list) { wish(e); once += !e.has("again"); }
		WANT(once >= 60);
		for (const Json& e : story["steps"].list) { text(e["key"].str(), e["text"]); text(e["key"].str(), e["thanks"]); when(e["key"].str(), e["when"]); goods(e["key"].str(), e["gives"]); }
		WANT(story["chapters"].size() == 6);
		for (size_t i = 1; i < 6; ++i) { text("chapter", story["chapters"][i]["title"]); text("chapter", story["chapters"][i]["text"]); when("chapter", story["chapters"][i]["when"]); goods("chapter", story["chapters"][i]["gives"]); }
		for (int f = 0; f < 4; ++f) { const Json& s = story["sources"][FolkIds[f]]; built("source", s["building"].str()); for (const char* k : { "title", "text", "asleep", "awake" }) text("source", s[k]); }
		for (const char* part : { "now", "waits" }) for (const auto& [k, v] : story[part].fields) text(k, v);
		for (int u = 1; u < 8; ++u) for (const char* k : { "title", "text" }) text(UnionIds[u], story["unions"][UnionIds[u]][k]);
		WANT(letter["events"].size() >= 40);
		for (const Json& e : letter["events"].list) { const std::string& k = e["key"].str(); text(k, e["title"]); text(k, e["text"]); text(k, e["hook"]); when(k, e["when"]); goods(k, e["gives"]); if (e.has("wish") && !wishes.count(e["wish"].str())) wrong(k, "no such wish"); }
		for (const char* who : { "orukan", "nuvali", "dumae", "pemso" })
			for (const char* k : { "kaynak", "senlik", "gelen", "gelenler", "bilesik", "esya", "istek", "yapi", "konuk", "yagmur", "kar", "sis", "bulut", "gunes", "neseli", "iyi", "durgun", "sakin" }) text(std::string(who) + " " + k, letter["evening"][who][k]);
		text("settled", letter["settled"]);
		WANT(d.file("visitors").size() >= 14);
		for (const Json& e : d.file("visitors").list)
		{
			const std::string& k = e["key"].str();
			text(k, e["name"]); text(k, e["hook"]); when(k, e["when"]); goods(k, e["brings"]); goods(k, e["wants"]);
			if (e["visits"].size() < 3 || !e["again"].size() || !e["brings"].size() || !e["wants"].size()) wrong(k, "too little of it");
			for (const Json& v : e["visits"].list) text(k, v["text"]), goods(k, v["gives"]);
			for (const Json& v : e["again"].list) text(k, v["text"]);
		}
		WANT(d.file("festivals").size() == 4);
		for (const Json& f : d.file("festivals").list) { const std::string& k = f["key"].str(); for (const char* w : { "name", "herald", "hook", "begin", "end" }) text(k, f[w]); WANT(f["wishes"].size() == 6 && f["end"].size() == 4); goods(k, f["gives"]); for (const Json& e : f["wishes"].list) wish(e); }
	}
};

/** Whether the bench can make what this wish asks for: some blueprint, something named or raw in one slot and what fits best in the others. */
static bool makeable(const Defs& d, const Craft& c, const Json& e)
{
	static std::vector<Substance> matter;
	if (matter.empty())
	{
		for (const Compound& k : c.compounds) matter.push_back(k.sample);
		for (size_t g = 0; g < d.goods.size(); ++g) if (d.goods[g].compound < 0 && d.goods[g].bench) matter.push_back(c.begin(d, { { int(g), 1 } }));
	}
	Wish w;
	w.blueprint = c.blueprint(e["make"].str()); w.compound = c.compound(e["compound"].str());
	for (const Json& j : e["traits"].list) w.traits.push_back(c.trait(j.str()));
	for (int q = 1, rank = e["quality"].whole(); q <= 100; ++q) if (std::string(gradeOf(float(q))) != gradeOf(float(q - 1)) && --rank == 0) w.quality = float(q);
	const Town none;
	for (size_t b = 0; b < c.blueprints.size(); ++b)
	{
		if (w.blueprint >= 0 && int(b) != w.blueprint) continue;
		std::vector<Substance> best;
		for (const Slot& s : c.blueprints[b].slots) best.push_back(*std::max_element(matter.begin(), matter.end(), [&](const Substance& x, const Substance& y) { return c.fits(x, s) < c.fits(y, s); }));
		for (size_t s = 0; s < best.size(); ++s)
			for (const Substance& m : matter)
				if (c.fits(m, c.blueprints[b].slots[s]) >= 0) { std::vector<Substance> parts = best; parts[s] = m; if (storyFits(none, w, c.assemble(int(b), parts))) return true; }
	}
	return false;
}

/** A town whose clock and people the test moves itself, and which gets what is asked of it. */
struct Play
{
	const Defs& d;
	const Craft& c;
	Town t;
	std::set<std::string> done, came, told;
	std::string promised;
	bool generous = true, print = false;

	Play(const Defs& defs, const Craft& craft, uint32_t seed) : d(defs), c(craft) { t.start(d, c, seed); if (t.story.size() == 0) storyStart(t); }
	int raise(int def, int x = 60, int y = 60)
	{
		Building b;
		b.id = t.nextId++; b.def = def; b.x = x; b.y = y; b.built = 1;
		t.buildings.push_back(b);
		storyEvent(t, "built", b.id);
		return b.id;
	}
	void settle(int n)
	{
		for (int i = 0; i < n; ++i)
		{
			Person p;
			const int f = t.dice.below(4);
			p.id = t.nextId++; p.folk = Folk(f); p.name = d.file("names")["names"][FolkIds[f]][size_t(t.dice.below(40))].str(); p.nature = d.file("names")["natures"][FolkIds[f]][size_t(t.dice.below(5))].str(); p.look = t.dice.below(3);
			if (p.name.empty()) p.name = "Rensa";
			p.home = raise(d.building(std::string(FolkIds[f]) + "_ev1"), 35 + int(t.people.size()) % 8 * 7, 35 + int(t.people.size()) / 8 * 7);
			if (t.people.size() > 4 && t.dice.below(2)) p.friendId = t.people[4 + size_t(t.dice.below(int(t.people.size()) - 4))].id;
			t.people.push_back(p);
			storyEvent(t, "joined", p.id);
		}
	}
	/** The Keeper calls at one place, as Town::call tells it. */
	void call(int calling, Spot at, Union u = Union::None)
	{
		Called k;
		k.id = t.nextId++; k.calling = calling; k.folk = d.callings[size_t(calling)].folk; k.way = { at }; k.unity = u;
		t.called = { k };
		storyEvent(t, "called", k.id);
	}
	/** What the elders teach, hour by hour: one at a time, never with a building or a blueprint, and what is taught gets used. */
	void lesson(int hour)
	{
		const Lesson l = storyLesson(t);
		const size_t open = size_t(std::count(t.openBuildings.begin(), t.openBuildings.end(), 1) + std::count(t.openBlueprints.begin(), t.openBlueprints.end(), 1) + std::count(t.openTechniques.begin(), t.openTechniques.end(), 1));
		if (l.stage == 1 && was.stage != 1)
		{
			if (hour < 8 || hour > 17) wrong("day " + std::to_string(int(t.day)), "a lesson at night");
			if (open != opened) wrong("day " + std::to_string(int(t.day)), "a lesson together with something new");
			if (t.day - learnt < 1.5) wrong("day " + std::to_string(int(t.day)), "two lessons at once");
		}
		if (l.stage && l.stage != was.stage) { const std::string s = storyNow(t); if (letters(s) > 110 || s.empty() || s.find('{') != std::string::npos) wrong("day " + std::to_string(int(t.day)), "bad advice for a lesson: " + s); if (print) std::printf("%d %02d  advice     %s\n", int(t.day), hour, s.c_str()); }
		if (l.stage == 3 && was.stage != 3) order.push_back(l.calling), learnt = t.day;
		was = l; opened = open;
		if (l.stage == 3 && t.dice.below(3) == 0) { call(l.calling, { 60, 60 }); WANT(storyLesson(t).stage == 0 && t.story["used"].has(d.callings[size_t(l.calling)].id)); }
		if (l.stage == 5) { const std::string no = storyReady(t); WANT(no.empty() == (storyLesson(t).stage == 0)); }
		if (l.stage == 4 && t.dice.below(2)) storyCome(t);
	}
	Lesson was;
	std::vector<int> order;
	double learnt = -9;
	size_t opened = 0;
	/** Whatever this wish wants, the town has it now; then it has to go through. */
	bool serve(int id)
	{
		const Wish w = *std::find_if(t.wishes.begin(), t.wishes.end(), [&](const Wish& o) { return o.id == id; });
		if (!w.festival.empty() && t.festival.empty()) return false;
		for (const Amount& a : w.goods) t.store[size_t(a.good)] += a.n;
		int def = w.building;
		for (size_t i = 0; def < 0 && !w.kind.empty() && i < d.buildings.size(); ++i) if (d.buildings[i].kind == w.kind) def = int(i);
		const auto home = [&](int who) -> const Building* { const Person* p = t.person(who); return p ? t.building(p->home) : nullptr; };
		const Building *h = home(w.person), *o = home(w.other);
		const int hx = h ? h->x : 60, hy = h ? h->y : 60;
		for (int i = 0; i < w.buildings; ++i) raise(def, o ? (hx + o->x) / 2 : hx, o ? (hy + o->y) / 2 : hy);
		if (w.path) t.path[Land::at(hx - 1, hy)] = 1;
		if (Building* b = t.building(t.person(w.person)->home); b && w.unity != Union::None) b->unity = w.unity;
		int item = -1;
		if (w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0)
		{
			Item i;
			i.id = item = t.nextId++; i.blueprint = std::max(w.blueprint, 0); i.quality = 100; i.traits = w.traits; i.name = "Singing Moon Glass Chime";
			Substance s;
			s.compound = w.compound;
			i.parts.push_back(s);
			t.items.push_back(i);
			storyEvent(t, "made", item);
		}
		if (w.calling >= 0)
		{
			WANT(!storyCan(t, w) && !storyFulfil(t, id, -1).empty() && storyCalls(t, w.calling).size() > 0);
			call(w.calling, { 5, 5 });
			WANT(std::any_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& x) { return x.id == id; }));      // far away is not at their door
			call(w.calling, { float(hx), float(hy) });
			if (std::any_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& x) { return x.id == id; })) wrong(w.key, "a calling at the door does not fulfil it");
			done.insert(w.key);
			return true;
		}
		if (!storyCan(t, w)) wrong(w.key, "cannot be fulfilled: " + w.need);
		if (const std::string no = storyFulfil(t, id, item); !no.empty()) wrong(w.key, no);
		done.insert(w.key);
		return true;
	}
	void hour()
	{
		const int before = int(std::round(t.day * 24));
		t.day = (before + 1) / 24.;
		const int h = (before + 1) % 24;
		const size_t post = t.letters.size();
		t.notices.clear();
		storyHour(t, h);
		lesson(h);
		if (h == 7) came.clear();
		for (const Notice& n : t.notices) came.insert(n.kind == Notice::Visitor ? "visitor" : n.kind == Notice::WishNew ? "wish" : n.kind == Notice::Festival ? "festival" : n.kind == Notice::Letter ? "event" : "");
		if (print) for (const Notice& n : t.notices) std::printf("%d %02d  %-10.10s %s\n        %s\n", int(t.day), h, n.kind == Notice::Letter ? "LETTER" : n.kind == Notice::WishNew ? "wish" : n.kind == Notice::Visitor ? "VISITOR" : n.kind == Notice::Festival ? "FESTIVAL" : n.kind == Notice::Source ? "SOURCE" : n.kind == Notice::Unlock ? "open" : "", n.title.c_str(), n.text.c_str());
		if (h == 19 && !promised.empty() && !came.count(promised)) wrong("day " + std::to_string(int(t.day)), "a promise was not kept: " + promised);
		if (h == 20 && t.festival != "dort_nefes")
		{
			if (t.letters.size() == post) wrong("day " + std::to_string(int(t.day)), "no evening letter");
			promised = t.story["next"]["kind"].str();
			if (promised == "sweep") promised = "visitor";
			if (promised.empty() || t.letters.back().text.find("\n\n") == std::string::npos) wrong("day " + std::to_string(int(t.day)), "nothing comes tomorrow");
		}
		else if (h == 20) promised.clear();
		if (t.wishes.size() > 5) wrong("day " + std::to_string(int(t.day)), "too many wishes");
		if (h >= 7 && h < 21 && t.wishes.empty()) wrong("day " + std::to_string(int(t.day)), "no wish");
		for (const Wish& w : t.wishes) if (w.title.empty() || w.text.empty() || w.need.empty() || w.title.find('{') != std::string::npos || w.text.find('{') != std::string::npos) wrong(w.key, "badly filled: " + w.text + " / " + w.need);
	}
};

int main(int argc, char** a)
{
	Defs d = readData(a[1]);
	Craft c;
	c.read(d);
	Reader r{ d, c, {}, {}, {}, {}, {} };
	r.all();

	std::set<std::string> done, events, guests, told;
	// Somebody who does nothing at all for thirty days.
	for (uint32_t seed : { 3, 4, 5 })
	{
		Play idle(d, c, seed);
		for (int h = 0; h < 30 * 24; ++h) idle.hour();
		WANT(idle.t.chapter == 1);
		for (const auto& [k, v] : idle.t.story["seen"].fields) events.insert(k);
	}

	// Somebody who does what is asked, until long after the Night. Everything that was written is met by one of them.
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Play p(d, c, seed);
		p.print = argc > 2 && seed == 1;
		int night = -1;
		p.raise(d.building("ocak")); p.raise(d.building("iskele")); p.raise(d.building("zanaat"));
		for (int h = 0; h < 260 * 24; ++h)
		{
			p.hour();
			if (h % 24 == 0 && p.t.people.size() < 40) p.settle(1);
			if (h % 24 == 10) { const int g = p.t.dice.below(int(p.t.foundCompounds.size())); if (g >= 0 && !p.t.foundCompounds.empty()) p.t.foundCompounds[size_t(g)] = 1; if (!p.t.foundTraits.empty()) p.t.foundTraits[size_t(p.t.dice.below(int(p.t.foundTraits.size())))] = 1; }
			if (h == 40 * 24) for (size_t i = 0; i < d.buildings.size(); ++i) p.raise(int(i), 20, 20), p.t.openBuildings[i] = 1;
			if (h == 40 * 24) std::fill(p.t.openBlueprints.begin(), p.t.openBlueprints.end(), uint8_t(1));
			if (h % 7 == 3) for (const Wish& w : std::vector<Wish>(p.t.wishes)) if (p.serve(w.id)) break;
			if (night < 0 && p.t.chapter == 6) night = int(p.t.day);
			// Whatever the story waits for can be read, until there is nothing left to wait for.
			if (h % 24 == 12) for (int f = -1; f < 4; ++f)
			{
				const std::string s = storyWaits(p.t, f);
				if (s.empty() ? night < 0 && (f < 0 || p.t.chapter > 1) : letters(s) > 190 || s.find('{') != std::string::npos || s.find(" .") != std::string::npos) wrong("day " + std::to_string(h / 24), "nobody knows what the story waits for: " + s);
				if (p.print && told.insert(s).second) std::printf("  waits: %s\n", s.c_str());
			}
		}
		std::printf("seed %u: the Night on day %d, %zu wishes, %zu letters\n", seed, night, p.done.size(), p.t.letters.size());
		WANT(night > 15 && night < 90);
		// All twelve are taught, the easy ones of all four first, the first one early.
		WANT(p.order.size() == 12 && storyLesson(p.t).stage == 0);
		for (size_t i = 1; i < p.order.size(); ++i) WANT(p.t.story["taught"][d.callings[size_t(p.order[i - 1])].id].num() < p.t.story["taught"][d.callings[size_t(p.order[i])].id].num());
		if (!p.order.empty()) { const CallingDef& k = d.callings[size_t(p.order[0])]; const double day = p.t.story["taught"][k.id].num(); if (!(day < 5 && (k.id == "sicak_eller" || k.id == "su_cek"))) wrong(k.id, "is the first calling on day " + std::to_string(day)); }
		for (int u = 1; u < 8; ++u) { p.t.notices.clear(); p.call(0, { 60, 60 }, Union(u)); p.call(0, { 60, 60 }, Union(u)); WANT(std::count_if(p.t.notices.begin(), p.t.notices.end(), [](const Notice& n) { return n.kind == Notice::Discovery && !n.title.empty() && !n.text.empty(); }) == 1); }
		p.t.notices.clear();
		p.t.scrolls.clear();
		for (int i = 0; i < 12; ++i) p.t.scrolls.push_back({ i, i, 50, 50, true });
		for (int i = 0; i < 24; ++i) storyEvent(p.t, "scroll", i % 12);
		for (int i = 0; i < 8; ++i) storyEvent(p.t, "old", i % 4);
		WANT(std::count_if(p.t.notices.begin(), p.t.notices.end(), [](const Notice& n) { return n.kind == Notice::Scroll; }) == 12 && std::count_if(p.t.notices.begin(), p.t.notices.end(), [](const Notice& n) { return n.kind == Notice::OldOne; }) == 4);
		for (const Json& e : d.file("scrolls").list) WANT(storyHinted(p.t, c.compound(e["find"].str())));
		WANT(std::all_of(p.t.source.begin(), p.t.source.end(), [](bool b) { return b; }));
		done.merge(p.done);
		for (const auto& [k, v] : p.t.story["seen"].fields) events.insert(k);
		for (const auto& [k, v] : p.t.story["visits"].fields) if (v.whole() > (k == "tozan" ? 1 : 3)) guests.insert(k);
		// Kept as a save keeps it.
		for (const Wish& w : p.t.wishes) { std::string e; const Json j = storyWrite(p.t, w); WANT(storyWrite(p.t, storyRead(p.t, Json::parse(j.write(), e))).write() == j.write()); }
	}
	for (const std::string& k : r.wishes) if (!done.count(k)) wrong(k, "nobody ever asked for it");
	for (const std::string& k : r.seen) if (!events.count(k)) wrong(k, "never happened");
	for (const std::string& k : r.visitors) if (!guests.count(k)) wrong(k, "did not come often enough");
	return Wrong != 0;
}
#endif
